#include "osc.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>

namespace dc
{
OscWriter::OscWriter(std::string_view address, std::string_view types)
{
  s(address);
  std::string t = ",";
  t += types;
  s(t);
}

void OscWriter::pad()
{
  while (m_buf.size() & 3u)
    m_buf.push_back(0);
}

OscWriter& OscWriter::s(std::string_view v)
{
  m_buf.insert(m_buf.end(), v.begin(), v.end());
  m_buf.push_back(0);
  pad();
  return *this;
}

OscWriter& OscWriter::i(std::int32_t v)
{
  auto u = std::uint32_t(v);
  m_buf.push_back(std::uint8_t(u >> 24));
  m_buf.push_back(std::uint8_t(u >> 16));
  m_buf.push_back(std::uint8_t(u >> 8));
  m_buf.push_back(std::uint8_t(u));
  return *this;
}

OscWriter& OscWriter::f(float v)
{
  std::uint32_t u;
  std::memcpy(&u, &v, 4);
  return i(std::int32_t(u));
}

namespace
{
bool read_string(const std::uint8_t* data, std::size_t size, std::size_t& pos, std::string& out)
{
  std::size_t start = pos;
  while (pos < size && data[pos] != 0)
    ++pos;
  if (pos >= size)
    return false;
  out.assign(reinterpret_cast<const char*>(data + start), pos - start);
  pos = (pos + 4) & ~std::size_t(3);
  return pos <= size;
}

bool read_i32(const std::uint8_t* data, std::size_t size, std::size_t& pos, std::uint32_t& out)
{
  if (pos + 4 > size)
    return false;
  out = (std::uint32_t(data[pos]) << 24) | (std::uint32_t(data[pos + 1]) << 16)
        | (std::uint32_t(data[pos + 2]) << 8) | std::uint32_t(data[pos + 3]);
  pos += 4;
  return true;
}
}

bool parse_osc(const std::uint8_t* data, std::size_t size, const std::function<void(const OscMessage&)>& on_message)
{
  if (size < 4)
    return false;
  if (size >= 16 && std::memcmp(data, "#bundle", 8) == 0)
  {
    std::size_t pos = 16;
    while (pos + 4 <= size)
    {
      std::uint32_t len = 0;
      read_i32(data, size, pos, len);
      if (pos + len > size)
        return false;
      parse_osc(data + pos, len, on_message);
      pos += len;
    }
    return true;
  }

  OscMessage msg;
  std::size_t pos = 0;
  if (!read_string(data, size, pos, msg.address) || msg.address.empty() || msg.address[0] != '/')
    return false;
  std::string types;
  if (pos < size && !read_string(data, size, pos, types))
    return false;
  for (std::size_t k = 1; k < types.size(); ++k)
  {
    OscArg arg;
    arg.type = types[k];
    std::uint32_t raw = 0;
    switch (arg.type)
    {
      case 'i':
        if (!read_i32(data, size, pos, raw))
          return false;
        arg.i = std::int32_t(raw);
        break;
      case 'f':
        if (!read_i32(data, size, pos, raw))
          return false;
        std::memcpy(&arg.f, &raw, 4);
        break;
      case 's':
      case 'S':
        if (!read_string(data, size, pos, arg.s))
          return false;
        arg.type = 's';
        break;
      case 'T':
        arg.type = 'i';
        arg.i = 1;
        break;
      case 'F':
      case 'N':
        arg.type = 'i';
        arg.i = 0;
        break;
      default:
        return false;
    }
    msg.args.push_back(std::move(arg));
  }
  on_message(msg);
  return true;
}

UdpSocket::~UdpSocket()
{
  close();
}

void UdpSocket::close()
{
  if (m_fd >= 0)
    ::close(m_fd);
  m_fd = -1;
  m_has_dest = false;
}

bool UdpSocket::open_sender(const std::string& host, int port)
{
  close();
  m_fd = ::socket(AF_INET, SOCK_DGRAM, 0);
  if (m_fd < 0)
    return false;
  sockaddr_in dest{};
  dest.sin_family = AF_INET;
  dest.sin_port = htons(std::uint16_t(port));
  if (inet_pton(AF_INET, host.c_str(), &dest.sin_addr) != 1)
  {
    std::fprintf(stderr, "osc: bad address %s\n", host.c_str());
    close();
    return false;
  }
  static_assert(sizeof(dest) <= sizeof(m_addr));
  std::memcpy(m_addr, &dest, sizeof(dest));
  m_has_dest = true;
  return true;
}

bool UdpSocket::bind_receiver(int port)
{
  close();
  m_fd = ::socket(AF_INET, SOCK_DGRAM, 0);
  if (m_fd < 0)
    return false;
  int yes = 1;
  setsockopt(m_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  int rcvbuf = 4 << 20;
  setsockopt(m_fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(std::uint16_t(port));
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  if (::bind(m_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
  {
    std::fprintf(stderr, "osc: cannot bind UDP port %d\n", port);
    close();
    return false;
  }
  fcntl(m_fd, F_SETFL, fcntl(m_fd, F_GETFL, 0) | O_NONBLOCK);
  return true;
}

void UdpSocket::send(const std::vector<std::uint8_t>& packet) const
{
  if (m_fd < 0 || !m_has_dest)
    return;
  ::sendto(m_fd, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(m_addr), sizeof(sockaddr_in));
}

int UdpSocket::poll(const std::function<void(const OscMessage&)>& on_message, int max_packets)
{
  if (m_fd < 0)
    return 0;
  std::uint8_t buf[65536];
  int count = 0;
  while (count < max_packets)
  {
    ssize_t n = ::recv(m_fd, buf, sizeof(buf), 0);
    if (n <= 0)
      break;
    parse_osc(buf, std::size_t(n), on_message);
    ++count;
  }
  return count;
}
}

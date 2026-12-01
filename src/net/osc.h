#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace dc
{
struct OscArg
{
  char type = 'i';
  std::int32_t i = 0;
  float f = 0.f;
  std::string s;

  float number() const { return type == 'f' ? f : float(i); }
};

struct OscMessage
{
  std::string address;
  std::vector<OscArg> args;
};

class OscWriter
{
public:
  explicit OscWriter(std::string_view address, std::string_view types);
  OscWriter& s(std::string_view v);
  OscWriter& i(std::int32_t v);
  OscWriter& f(float v);
  const std::vector<std::uint8_t>& bytes() const { return m_buf; }

private:
  void pad();
  std::vector<std::uint8_t> m_buf;
};

bool parse_osc(const std::uint8_t* data, std::size_t size, const std::function<void(const OscMessage&)>& on_message);

class UdpSocket
{
public:
  UdpSocket() = default;
  UdpSocket(const UdpSocket&) = delete;
  UdpSocket& operator=(const UdpSocket&) = delete;
  ~UdpSocket();

  bool open_sender(const std::string& host, int port);
  bool bind_receiver(int port);
  void close();
  bool is_open() const { return m_fd >= 0; }

  void send(const std::vector<std::uint8_t>& packet) const;
  int poll(const std::function<void(const OscMessage&)>& on_message, int max_packets = 4096);

private:
  int m_fd = -1;
  std::uint8_t m_addr[16]{};
  bool m_has_dest = false;
};
}

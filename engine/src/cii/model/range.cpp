#include "cii/model/range.hpp"

#include <arpa/inet.h>  // Linux API for IP

#include <bit>
#include <sstream>

#include "cii/util/error.hpp"

namespace cii::model {

std::uint32_t parse_address(const std::string &text) {
  in_addr address{};
  if (inet_pton(AF_INET, text.c_str(), &address) != 1) {
    throw util::InputError(text + " is not an IPv4 address");
  }
  return ntohl(address.s_addr);  // the bytes are in network order: the high one first
}

Range parse_cidr(const std::string &text) {
  std::istringstream in(text);
  std::string address_text;
  std::getline(in, address_text, '/');  // reads first from stream until '/' into address text.
  int prefix_length = 0;
  const bool valid = in >> prefix_length && in.eof() && prefix_length >= 0 && prefix_length <= 32;
  if (!valid) {
    throw util::InputError(text + ": a range must end with / and a number from 0 to 32");
  }
  const std::uint32_t address = parse_address(address_text);
  // The mask: prefix_length ones and then zeros.
  const auto mask = static_cast<std::uint32_t>(0xFFFFFFFFull << (32 - prefix_length));
  return {.first = address & mask, .last = address | ~mask};  // network address, broadcast address
}

std::string address_to_text(std::uint32_t address) {
  const in_addr bytes{.s_addr = htonl(address)};
  char text[INET_ADDRSTRLEN] = "";
  inet_ntop(AF_INET, &bytes, text,
            sizeof(text));  // Converts the binary IPv4 address to a human-readable string
                            // representation (e.g., "192.168.1.1").
  return text;
}

std::string cidr_to_text(const Range &range) {
  // ^ gives 0 for equal bits, so the zeros on the left are the bits of the mask.
  const int prefix_length = std::countl_zero(range.first ^ range.last);  // prefix value of the cidr
  return address_to_text(range.first) + "/" +
         std::to_string(prefix_length);  // format xxx.xxx.xxx.xxx/yy
}

}  // namespace cii::model

#include "cii/model/range.hpp"

#include <arpa/inet.h>  // Linux API for IP

#include <sstream>

#include "cii/util/error.hpp"

namespace cii::model {

std::uint32_t parse_address(const std::string& text) {
  in_addr address{};
  if (inet_pton(AF_INET, text.c_str(), &address) != 1) {
    throw util::InputError(text + " is not an IPv4 address");
  }
  return ntohl(address.s_addr);  // the bytes are in network order: the high one first
}

Range parse_cidr(const std::string& text) {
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

}  // namespace cii::model

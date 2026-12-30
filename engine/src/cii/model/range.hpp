// A range of numbers. The engine keeps IP addresses, ports and protocols this way.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cii::model {

// Every number from first to last, including both. An IP address is one 32-bit number.
struct Range {
  std::uint32_t first = 0;
  std::uint32_t last = 0;
};

// Turns the text of an address into a number.
// Throws InputError if the text is not an IPv4 address.
std::uint32_t parse_address(const std::string &text);

// Turns an address with a mask into a range, from the network address to the broadcast
// address. Throws InputError if the text is not a range.
Range parse_cidr(const std::string &text);

// Turns the number of an address back into text: the opposite of parse_address.
std::string address_to_text(std::uint32_t address);

// Turns a range back into text: its first address, / and the length of the mask. The opposite of
// parse_cidr, so it is right only for a range that came from a mask.
std::string cidr_to_text(const Range &range);

// The numbers that are in both ranges. The result is empty if there are none.
Range range_intersect(const Range &a, const Range &b);

// A range is empty if it ends before it starts.
bool range_is_empty(const Range &range);

// What remains of a after the numbers of b are taken out: two ranges, one or none.
std::vector<Range> range_subtract(const Range &a, const Range &b);

}  // namespace cii::model

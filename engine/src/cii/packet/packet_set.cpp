#include "cii/packet/packet_set.hpp"

namespace cii::packet {

using model::Range;
using model::range_intersect;
using model::range_is_empty;
using model::range_subtract;

namespace {

// Adds all the boxes of one set to the end of another.
void set_append(PacketSet &set, const PacketSet &added) {
  for (const Box &box : added) {
    set.push_back(box);
  }
}

}  // namespace

Box box_intersect(const Box &a, const Box &b) {
  return {.addresses = range_intersect(a.addresses, b.addresses),
          .protocols = range_intersect(a.protocols, b.protocols),
          .ports = range_intersect(a.ports, b.ports)};
}

bool box_is_empty(const Box &box) {
  return range_is_empty(box.addresses) || range_is_empty(box.protocols) ||
         range_is_empty(box.ports);
}

PacketSet box_subtract(const Box &a, const Box &b) {
  const Box shared = box_intersect(a, b);  // the part to take out of a
  if (box_is_empty(shared)) {
    return {a};  // nothing to take out: a stays whole
  }
  PacketSet remaining;  // the parts of a that stay
  // The protocols before and after the shared ones, with all the addresses and ports of a.
  for (const Range &protocols : range_subtract(a.protocols, b.protocols)) {
    remaining.push_back({.addresses = a.addresses, .protocols = protocols, .ports = a.ports});
  }
  // Inside the shared protocols: the addresses before and after, with all the ports of a.
  for (const Range &addresses : range_subtract(a.addresses, b.addresses)) {
    remaining.push_back({.addresses = addresses, .protocols = shared.protocols, .ports = a.ports});
  }
  // Inside the shared protocols and addresses: the ports before and after.
  for (const Range &ports : range_subtract(a.ports, b.ports)) {
    remaining.push_back(
        {.addresses = shared.addresses, .protocols = shared.protocols, .ports = ports});
  }
  return remaining;
}

// Time: O(n), where n is the number of boxes in the set. Memory: O(n).
PacketSet set_subtract_box(const PacketSet &set, const Box &box) {
  PacketSet remaining;  // the parts of the set that stay
  for (const Box &part : set) {
    // Take the box out of one part of the set, and keep the pieces that remain of that part.
    set_append(remaining, box_subtract(part, box));
  }
  return remaining;
}

// Time: O(m * k), where m is the number of boxes in b, and k is the length of the longest list of
// remaining boxes on the way. In the worst case k is O((n + m)^3), where n is the number of boxes
// in a. Memory: O(k).
PacketSet set_subtract(const PacketSet &a, const PacketSet &b) {
  PacketSet remaining = a;  // start with all of a
  for (const Box &box : b) {
    remaining = set_subtract_box(remaining, box);  // take out one box of b each time
  }
  return remaining;
}

// Time: O(m * k), where m is the number of boxes in a, and k is the length of the longest list of
// what remains of b on the way. Memory: O(m + k).
PacketSet set_unite(const PacketSet &a, const PacketSet &b) {
  PacketSet result = a;                    // all of a
  set_append(result, set_subtract(b, a));  // and what is new in b
  return result;
}

// Time: O(n), where n is the number of boxes in the set. Memory: O(n).
PacketSet set_intersect_box(const PacketSet &set, const Box &box) {
  PacketSet shared;  // the parts of the set that are inside the box
  for (const Box &part : set) {
    const Box both = box_intersect(part, box);
    if (!box_is_empty(both)) {  // a set never holds an empty box
      shared.push_back(both);
    }
  }
  return shared;
}

// Time: O(n * m), where n and m are the numbers of boxes in a and in b. Memory: O(n * m).
PacketSet set_intersect(const PacketSet &a, const PacketSet &b) {
  PacketSet shared;
  for (const Box &box : b) {
    set_append(shared, set_intersect_box(a, box));  // the part of a that is inside this box
  }
  return shared;
}

}  // namespace cii::packet

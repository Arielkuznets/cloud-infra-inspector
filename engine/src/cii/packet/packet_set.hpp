// Sets of packets. The algorithm works with them, and never with one packet at a time.
#pragma once

#include <vector>

#include "cii/model/range.hpp"

namespace cii::packet {

// All the packets whose address, protocol and port are inside these ranges.
struct Box {
  model::Range addresses;
  model::Range protocols;
  model::Range ports;
};

// A set of packets: a list of boxes. No packet is in two of them.
using PacketSet = std::vector<Box>;

// The packets that are in both boxes.
Box box_intersect(const Box &a, const Box &b);

// A box is empty if one of its ranges is empty.
bool box_is_empty(const Box &box);

// What remains of a after the packets of b are taken out: up to six boxes.
PacketSet box_subtract(const Box &a, const Box &b);

// What remains of a set after the packets of one box are taken out.
PacketSet set_subtract_box(const PacketSet &set, const Box &box);

// The packets of a that are not in b.
PacketSet set_subtract(const PacketSet &a, const PacketSet &b);

// The packets that are in at least one of the two sets.
PacketSet set_unite(const PacketSet &a, const PacketSet &b);

// The part of a set that is inside one box.
PacketSet set_intersect_box(const PacketSet &set, const Box &box);

// The packets that are in both sets.
PacketSet set_intersect(const PacketSet &a, const PacketSet &b);

}  // namespace cii::packet

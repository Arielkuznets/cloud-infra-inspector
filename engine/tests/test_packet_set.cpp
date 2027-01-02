// Unit tests for packet/packet_set.hpp: operations on sets of packets.
#include <gtest/gtest.h>

#include <algorithm>

#include "cii/model/range.hpp"
#include "cii/packet/packet_set.hpp"

namespace {

using cii::model::cidr_to_text;
using cii::model::parse_cidr;
using cii::model::Range;
using cii::packet::Box;
using cii::packet::box_intersect;
using cii::packet::box_is_empty;
using cii::packet::box_subtract;
using cii::packet::PacketSet;
using cii::packet::set_intersect;
using cii::packet::set_subtract;
using cii::packet::set_subtract_box;
using cii::packet::set_unite;

TEST(PacketSet, OnlyWhatBothLayersAllowPasses) {
  const Box group{parse_cidr("0.0.0.0/0"), {6, 6}, {3306, 3306}};
  const Box office{parse_cidr("203.0.113.0/24"), {0, 255}, {0, 65535}};
  const Box shared = box_intersect(group, office);
  EXPECT_FALSE(box_is_empty(shared));
  EXPECT_EQ(cidr_to_text(shared.addresses), "203.0.113.0/24");
  EXPECT_EQ(shared.protocols.last, 6U);
  EXPECT_EQ(shared.ports.first, 3306U);
}

TEST(PacketSet, OneEmptyRangeIsEnoughForAnEmptyBox) {
  const Box tcp{parse_cidr("0.0.0.0/0"), {6, 6}, {22, 22}};
  const Box udp{parse_cidr("0.0.0.0/0"), {17, 17}, {22, 22}};
  EXPECT_TRUE(box_is_empty(box_intersect(tcp, udp)));
}

TEST(PacketSet, TakingOutTheMiddleLeavesSixBoxes) {
  const Box all{parse_cidr("0.0.0.0/0"), {0, 255}, {0, 65535}};
  const Box blocked{parse_cidr("198.51.100.0/24"), {6, 6}, {3306, 3306}};
  EXPECT_EQ(box_subtract(all, blocked).size(), 6U);
  EXPECT_EQ(box_subtract(blocked, all).size(), 0U);
}

// One box is cut in two, one is not touched, and one is covered.
TEST(PacketSet, BoxIsTakenOutOfEveryBoxOfASet) {
  const Range all{0, 65535};
  const PacketSet set{{all, {6, 6}, {20, 30}}, {all, {6, 6}, {80, 80}}, {all, {6, 6}, {25, 25}}};
  const PacketSet remaining = set_subtract_box(set, {all, {6, 6}, {25, 25}});
  ASSERT_EQ(remaining.size(), 3U);
  EXPECT_EQ(remaining[0].ports.last, 24U);
  EXPECT_EQ(remaining[1].ports.first, 26U);
  EXPECT_EQ(remaining[2].ports.first, 80U);
}

TEST(PacketSet, PortsOfTwoRulesAreWrittenOnce) {
  const Range all{0, 65535};
  const PacketSet united = set_unite({{all, {6, 6}, {20, 100}}}, {{all, {6, 6}, {80, 443}}});
  ASSERT_EQ(united.size(), 2U);
  EXPECT_EQ(united[0].ports.last, 100U);
  EXPECT_EQ(united[1].ports.first, 101U);
  EXPECT_EQ(united[1].ports.last, 443U);
}

TEST(PacketSet, EveryBoxMeetsEveryBoxOfTheOtherSet) {
  const Range all{0, 65535};
  const PacketSet a{{all, {6, 6}, {20, 100}}, {all, {6, 6}, {200, 300}}};
  const PacketSet b{{all, {6, 6}, {80, 250}}, {all, {6, 6}, {290, 400}}};
  const PacketSet shared = set_intersect(a, b);
  ASSERT_EQ(shared.size(), 3U);
  EXPECT_EQ(shared[0].ports.first, 80U);
  EXPECT_EQ(shared[1].ports.last, 250U);
  EXPECT_EQ(shared[2].ports.first, 290U);
}

// A tiny world of 3 addresses, 3 protocols and 3 ports, where every packet can be checked.
constexpr std::uint32_t kSize = 3;

std::vector<Range> all_ranges() {
  return {{0, 0}, {0, 1}, {0, 2}, {1, 1}, {1, 2}, {2, 2}};
}

std::vector<Box> all_boxes() {
  std::vector<Box> boxes;
  for (const Range &addresses : all_ranges()) {
    for (const Range &protocols : all_ranges()) {
      for (const Range &ports : all_ranges()) {
        boxes.push_back({addresses, protocols, ports});
      }
    }
  }
  return boxes;
}

bool holds(const Range &range, std::uint32_t number) {
  return range.first <= number && number <= range.last;
}

// How many boxes of the set hold the packet with this number, from 0 to 26.
std::ptrdiff_t times_in(const PacketSet &set, std::uint32_t packet) {
  return std::ranges::count_if(set, [packet](const Box &box) {
    return holds(box.addresses, packet / (kSize * kSize)) &&
           holds(box.protocols, packet / kSize % kSize) && holds(box.ports, packet % kSize);
  });
}

// For how many packets one of the three operations on a and b gives a wrong answer.
int wrong_packets(const PacketSet &a, const PacketSet &b) {
  const PacketSet united = set_unite(a, b);
  const PacketSet remaining = set_subtract(a, b);
  const PacketSet shared = set_intersect(a, b);
  int wrong = 0;
  for (std::uint32_t packet = 0; packet < kSize * kSize * kSize; ++packet) {
    const std::ptrdiff_t in_a = times_in(a, packet);
    const std::ptrdiff_t in_b = times_in(b, packet);
    wrong += times_in(united, packet) != std::max(in_a, in_b) ? 1 : 0;
    wrong += times_in(remaining, packet) != in_a * (1 - in_b) ? 1 : 0;
    wrong += times_in(shared, packet) != in_a * in_b ? 1 : 0;
  }
  return wrong;
}

TEST(PacketSet, EveryTwoBoxesAreRightForEveryPacket) {
  const std::vector<Box> boxes = all_boxes();
  int wrong = 0;
  for (const Box &a : boxes) {
    for (const Box &b : boxes) {
      wrong += wrong_packets({a}, {b});
    }
  }
  EXPECT_EQ(wrong, 0);
}

// Every set here is made of two boxes. The steps pick different pairs, always the same ones.
TEST(PacketSet, SetsOfTwoBoxesAreRightForEveryPacket) {
  const std::vector<Box> boxes = all_boxes();
  const std::size_t n = boxes.size();
  int wrong = 0;
  for (std::size_t i = 0; i < n; i += 2) {
    for (std::size_t j = 1; j < n; j += 3) {
      const PacketSet a = set_unite({boxes[i]}, {boxes[(i * 31 + 7) % n]});
      const PacketSet b = set_unite({boxes[j]}, {boxes[(j * 17 + 5) % n]});
      wrong += wrong_packets(a, b);
    }
  }
  EXPECT_EQ(wrong, 0);
}

}  // namespace

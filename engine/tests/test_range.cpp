// Unit tests for model/range.hpp: from the text of an address or a range to numbers,
// and back.
#include <gtest/gtest.h>

#include "cii/model/range.hpp"
#include "cii/util/error.hpp"

namespace {

using cii::model::address_to_text;
using cii::model::cidr_to_text;
using cii::model::parse_address;
using cii::model::parse_cidr;
using cii::model::Range;
using cii::util::InputError;

TEST(Range, AddressIsOneNumber) {
  EXPECT_EQ(parse_address("10.20.1.0"), 169083136u);
}

// Every part of an address is at most 255.
TEST(Range, BrokenAddressIsStopped) {
  EXPECT_THROW(parse_address("10.20.300.0"), InputError);
}

TEST(Range, NumberGoesBackToTheSameAddress) {
  for (const char *text : {"0.0.0.0", "10.20.1.207", "255.255.255.255"}) {
    EXPECT_EQ(address_to_text(parse_address(text)), text);
  }
}

TEST(Range, RangeGoesBackToItsAddressAndMask) {
  for (const char *text : {"0.0.0.0/0", "10.20.1.0/24", "10.20.1.207/32"}) {
    EXPECT_EQ(cidr_to_text(parse_cidr(text)), text);
  }
}

// Any address of the subnet gives the same range.
TEST(Range, SubnetGoesFromItsFirstAddressToItsLast) {
  const Range range = parse_cidr("10.20.1.207/24");
  EXPECT_EQ(range.first, parse_address("10.20.1.0"));
  EXPECT_EQ(range.last, parse_address("10.20.1.255"));
}

// The case that needs a mask of 64 bits.
TEST(Range, SlashZeroIsTheWholeInternet) {
  const Range range = parse_cidr("0.0.0.0/0");
  EXPECT_EQ(range.first, 0u);
  EXPECT_EQ(range.last, 4294967295u);
}

// No number after the address, text after the number, and numbers outside 0 to 32.
TEST(Range, BrokenRangeIsStopped) {
  for (const char *text : {"10.20.1.0", "10.20.1.0/24abc", "10.20.1.0/-1", "10.20.1.0/33"}) {
    EXPECT_THROW(parse_cidr(text), InputError) << text;
  }
}

}  // namespace

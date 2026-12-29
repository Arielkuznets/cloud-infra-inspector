// Unit tests for io/network_json.hpp: from the network model to JSON.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "cii/io/network_json.hpp"
#include "cii/model/range.hpp"

namespace {

using cii::io::network_to_json;
using cii::model::Network;
using cii::model::NetworkInterface;
using cii::model::parse_address;
using cii::model::parse_cidr;
using nlohmann::json;

TEST(NetworkJson, EveryComponentIsWrittenUnderItsId) {
  Network network;
  network.vpcs["vpc-1"].region = "here";
  network.vpcs["vpc-1"].addresses = {parse_cidr("10.0.0.0/16")};
  network.subnets["subnet-1"].vpc = "vpc-1";
  network.subnets["subnet-1"].addresses = parse_cidr("10.0.1.0/24");
  NetworkInterface card;
  card.id = "eni-1";
  card.subnet = "subnet-1";
  card.private_addresses = {parse_address("10.0.1.7")};
  network.servers["i-1"].name = "web";
  network.servers["i-1"].network_interfaces = {card};
  network.warnings = {"something is not analyzed"};

  EXPECT_EQ(network_to_json(network), json::parse(R"({
    "servers": {"i-1": {"name": "web", "running": true, "network_interfaces": [
      {"id": "eni-1", "subnet": "subnet-1",
       "private_addresses": ["10.0.1.7"], "public_addresses": []}]}},
    "subnets": {"subnet-1": {"vpc": "vpc-1", "addresses": "10.0.1.0/24"}},
    "vpcs": {"vpc-1": {"region": "here", "addresses": ["10.0.0.0/16"]}},
    "warnings": ["something is not analyzed"]
  })"));
}

TEST(NetworkJson, EmptyNetworkHasNoNulls) {
  EXPECT_EQ(network_to_json({}),
            json::parse(R"({"servers": {}, "subnets": {}, "vpcs": {}, "warnings": []})"));
}

}  // namespace

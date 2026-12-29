#include "cii/io/network_json.hpp"

#include <cstdint>
#include <set>

#include "cii/model/range.hpp"

namespace cii::io {

using model::address_to_text;
using model::cidr_to_text;
using model::Network;
using model::NetworkInterface;
using model::Range;
using model::Server;
using model::Subnet;
using model::Vpc;
using nlohmann::json;

namespace {

// Turns a set of addresses into a JSON list of texts.
json addresses_to_json(const std::set<std::uint32_t> &addresses) {
  json list = json::array();
  for (const std::uint32_t address : addresses) {
    list.push_back(address_to_text(address));
  }
  return list;
}

// Turns one network card into a JSON object: its id, its subnet and its addresses.
json card_to_json(const NetworkInterface &card) {
  json result;
  result["id"] = card.id;
  result["subnet"] = card.subnet;
  result["private_addresses"] = addresses_to_json(card.private_addresses);
  result["public_addresses"] = addresses_to_json(card.public_addresses);
  return result;
}

// Turns one server into a JSON object: its name, if it is running, and its network cards.
json server_to_json(const Server &server) {
  json result;
  result["name"] = server.name;
  result["running"] = server.running;
  result["network_interfaces"] = json::array();
  for (const NetworkInterface &card : server.network_interfaces) {
    result["network_interfaces"].push_back(card_to_json(card));
  }
  return result;
}

// Turns one subnet into a JSON object: its VPC and its addresses.
json subnet_to_json(const Subnet &subnet) {
  json result;
  result["vpc"] = subnet.vpc;
  result["addresses"] = cidr_to_text(subnet.addresses);
  return result;
}

// Turns one VPC into a JSON object: its region and its ranges of addresses.
json vpc_to_json(const Vpc &vpc) {
  json result;
  result["region"] = vpc.region;
  result["addresses"] = json::array();
  for (const Range &range : vpc.addresses) {
    result["addresses"].push_back(cidr_to_text(range));
  }
  return result;
}

}  // namespace

json network_to_json(const Network &network) {
  json result;
  result["servers"] = json::object();
  for (const auto &[id, server] : network.servers) {
    result["servers"][id] = server_to_json(server);
  }
  result["subnets"] = json::object();
  for (const auto &[id, subnet] : network.subnets) {
    result["subnets"][id] = subnet_to_json(subnet);
  }
  result["vpcs"] = json::object();
  for (const auto &[id, vpc] : network.vpcs) {
    result["vpcs"][id] = vpc_to_json(vpc);
  }
  result["warnings"] = network.warnings;
  return result;
}

}  // namespace cii::io

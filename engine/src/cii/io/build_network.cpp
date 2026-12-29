#include "cii/io/build_network.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <map>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "cii/model/range.hpp"
#include "cii/util/error.hpp"

namespace cii::io {

using model::InternetGateway;
using model::Network;
using model::NetworkAcl;
using model::NetworkInterface;
using model::parse_address;
using model::parse_cidr;
using model::Range;
using model::Route;
using model::RouteTable;
using model::Rule;
using model::SecurityGroup;
using model::Server;
using model::Subnet;
using model::Vpc;
using nlohmann::json;
using util::InputError;

namespace {

// The fields that can hold the next hop of a route, one for every kind of component.
constexpr std::array kNextHopFields{"GatewayId",          "TransitGatewayId",
                                    "NatGatewayId",       "VpcPeeringConnectionId",
                                    "NetworkInterfaceId", "EgressOnlyInternetGatewayId",
                                    "LocalGatewayId",     "CarrierGatewayId",
                                    "CoreNetworkArn"};

// Turns the text of a number into the number. Throws InputError if it is not from 0 to max.
std::uint32_t parse_number(const std::string &text, int max) {
  std::istringstream in(text);
  int number = 0;
  const bool valid = in >> number && in.eof() && number >= 0 && number <= max;
  if (!valid) {
    throw InputError(text + ": this is not a number from 0 to " + std::to_string(max));
  }
  return static_cast<std::uint32_t>(number);
}

// Turns a protocol into the range of its number. AWS writes the common ones by name, the
// others by number, and all of them together as -1.
Range parse_protocols(const std::string &name) {
  static const std::map<std::string, Range> kNames{
      {"tcp", {6, 6}}, {"udp", {17, 17}}, {"icmp", {1, 1}}, {"icmpv6", {58, 58}}, {"-1", {0, 255}}};
  if (kNames.contains(name)) {
    return kNames.at(name);
  }
  const std::uint32_t number = parse_number(name, 255);
  return {number, number};
}

// Returns the ports of a rule. ICMP has no ports, so the type of the message takes their
// place. A rule of another protocol covers everything.
Range parse_ports(const json &item) {
  const std::string protocol = item.at("IpProtocol");
  if (protocol == "tcp" || protocol == "udp") {
    return {item.at("FromPort"), item.at("ToPort")};
  }
  if (protocol == "icmp" && item.at("FromPort") != -1) {
    return {item.at("FromPort"), item.at("FromPort")};
  }
  return {0, 65535};
}

// Turns a list into ranges. Every record has its address in the given field.
std::vector<Range> parse_ranges(const json &list, const std::string &field) {
  std::vector<Range> ranges;
  for (const json &item : list) {
    ranges.push_back(parse_cidr(item.at(field)));
  }
  return ranges;
}

// Turns one record into rules, one for every address in it, and adds them to the others.
void add_rules(const json &item, std::vector<Rule> &rules) {
  Rule rule;
  rule.protocols = parse_protocols(item.at("IpProtocol"));
  rule.ports = parse_ports(item);
  for (const Range &addresses : parse_ranges(item.at("IpRanges"), "CidrIp")) {
    rule.addresses = addresses;
    rules.push_back(rule);
  }
}

// Turns a list of records into rules.
std::vector<Rule> parse_rules(const json &list) {
  std::vector<Rule> rules;
  for (const json &item : list) {
    add_rules(item, rules);
  }
  return rules;
}

// Returns the ports of an entry in a network ACL, like parse_ports. AWS writes them in
// other fields there.
Range parse_entry_ports(const json &item) {
  if (item.contains("PortRange")) {
    return {item.at("PortRange").at("From"), item.at("PortRange").at("To")};
  }
  if (item.contains("IcmpTypeCode") && item.at("IcmpTypeCode").at("Type") != -1) {
    return {item.at("IcmpTypeCode").at("Type"), item.at("IcmpTypeCode").at("Type")};
  }
  return {0, 65535};
}

// Turns an entry of a network ACL into a rule.
Rule parse_entry(const json &item) {
  Rule rule;
  rule.addresses = parse_cidr(item.at("CidrBlock"));
  rule.protocols = parse_protocols(item.at("Protocol"));
  rule.ports = parse_entry_ports(item);
  rule.allow = item.at("RuleAction") == "allow";
  rule.number = item.at("RuleNumber");
  return rule;
}

// Turns a record into a network ACL. Its rules are sorted in the order of checking.
NetworkAcl parse_network_acl(const json &item) {
  NetworkAcl acl;
  for (const json &entry : item.at("Entries")) {
    if (!entry.contains("CidrBlock")) {
      continue;  // an entry of IPv6 addresses
    }
    if (entry.at("Egress")) {
      acl.outbound.push_back(parse_entry(entry));
    } else {
      acl.inbound.push_back(parse_entry(entry));
    }
  }
  std::ranges::sort(acl.inbound, {}, &Rule::number);
  std::ranges::sort(acl.outbound, {}, &Rule::number);
  return acl;
}

// Returns the id of the component that a row of a route table sends the traffic to.
std::string parse_next_hop(const json &item) {
  for (const char *field : kNextHopFields) {
    if (item.contains(field)) {
      return item.at(field);
    }
  }
  return "unknown";
}

// Turns a row of a route table into a route.
Route parse_route(const json &item) {
  Route route;
  route.destination = parse_cidr(item.at("DestinationCidrBlock"));
  route.next_hop = parse_next_hop(item);
  return route;
}

// Turns a record into a route table. Only the rows of IPv4 addresses are read.
RouteTable parse_route_table(const json &item) {
  RouteTable table;
  for (const json &row : item.at("Routes")) {
    if (row.contains("DestinationCidrBlock")) {
      table.routes.push_back(parse_route(row));
    }
  }
  return table;
}

// Returns the name of a component, which AWS keeps in a tag. It is empty if there is none.
std::string find_name(const json &item) {
  for (const json &tag : item.value("Tags", json::array())) {
    if (tag.at("Key") == "Name") {
      return tag.at("Value");
    }
  }
  return "";
}

// Adds the public address of a record to a card, if the record has one.
void add_public_address(const json &item, NetworkInterface &card) {
  const json association = item.value("Association", json::object());
  if (association.contains("PublicIp")) {
    card.public_addresses.insert(parse_address(association.at("PublicIp")));
  }
}

// Turns a record into a network card. AWS writes a public address both in the card and next
// to the private address that it belongs to.
NetworkInterface parse_card(const json &item) {
  NetworkInterface card;
  card.id = item.at("NetworkInterfaceId");
  card.subnet = item.at("SubnetId");
  add_public_address(item, card);
  for (const json &group : item.at("Groups")) {
    card.security_groups.push_back(group.at("GroupId"));
  }
  for (const json &address : item.at("PrivateIpAddresses")) {
    card.private_addresses.insert(parse_address(address.at("PrivateIpAddress")));
    add_public_address(address, card);
  }
  return card;
}

// Adds a warning for everything inside a record that the engine does not analyze.
void add_warnings(const json &data, const std::string &id, Network &network) {
  // The field in which AWS writes it, and what it is.
  static const std::map<std::string, std::string> kNotAnalyzed{
      {"TransitGatewayId", "a route to a Transit Gateway"},
      {"NatGatewayId", "a route to a NAT Gateway"},
      {"VpcPeeringConnectionId", "a route to another VPC"},
      {"DestinationIpv6CidrBlock", "a route for IPv6 addresses"},
      {"DestinationPrefixListId", "a route for a prefix list"},
      {"UserIdGroupPairs", "a rule for another Security Group"},
      {"Ipv6Ranges", "a rule for IPv6 addresses"},
      {"Ipv6CidrBlock", "a rule for IPv6 addresses"},
      {"PrefixListIds", "a rule for a prefix list"}};
  for (const auto &[field, meaning] : kNotAnalyzed) {
    if (data.contains(field) && !data.at(field).empty()) {
      network.warnings.insert(id + ": " + meaning + " is not analyzed");
    }
  }
  for (const json &inner : data) {
    if (inner.is_structured()) {
      add_warnings(inner, id, network);
    }
  }
}

// Adds the networks of Vpcs.json.
void add_vpcs(const json &list, const std::string &region, Network &network) {
  for (const json &item : list) {
    Vpc vpc;
    vpc.region = region;
    vpc.addresses = parse_ranges(item.at("CidrBlockAssociationSet"), "CidrBlock");
    const std::string id = item.at("VpcId");
    network.vpcs[id] = vpc;
  }
}

// Adds the subnets of Subnets.json. Their route tables and ACLs are in other files.
void add_subnets(const json &list, Network &network) {
  for (const json &item : list) {
    Subnet subnet;
    subnet.vpc = item.at("VpcId");
    subnet.addresses = parse_cidr(item.at("CidrBlock"));
    const std::string id = item.at("SubnetId");
    network.subnets[id] = subnet;
  }
}

// Adds the gateways of InternetGateways.json.
void add_internet_gateways(const json &list, Network &network) {
  for (const json &item : list) {
    InternetGateway gateway;
    const json &attachments = item.at("Attachments");
    if (!attachments.empty()) {
      gateway.vpc = attachments[0].at("VpcId");
    }
    const std::string id = item.at("InternetGatewayId");
    network.internet_gateways[id] = gateway;
  }
}

// Adds the groups of SecurityGroups.json.
void add_security_groups(const json &list, Network &network) {
  for (const json &item : list) {
    SecurityGroup group;
    group.inbound = parse_rules(item.at("IpPermissions"));
    group.outbound = parse_rules(item.at("IpPermissionsEgress"));
    const std::string id = item.at("GroupId");
    network.security_groups[id] = group;
    add_warnings(item, id, network);
  }
}

// Returns the component that has this id. Throws InputError if it is not in the input.
template <typename Component>
Component &find_by_id(std::map<std::string, Component> &components, const std::string &id) {
  if (!components.contains(id)) {
    throw InputError(id + ": this id is not in the input");
  }
  return components.at(id);
}

// Writes the id of an ACL in every subnet that uses it.
void connect_subnets(const json &item, const std::string &acl_id, Network &network) {
  for (const json &association : item.at("Associations")) {
    find_by_id(network.subnets, association.at("SubnetId")).network_acl = acl_id;
  }
}

// Adds the ACLs of NetworkAcls.json.
void add_network_acls(const json &list, Network &network) {
  for (const json &item : list) {
    const std::string id = item.at("NetworkAclId");
    network.network_acls[id] = parse_network_acl(item);
    connect_subnets(item, id, network);
    add_warnings(item, id, network);
  }
}

// Writes the id of a route table in every subnet that is connected to it, and in the VPC if
// this is its main table.
void connect_to_table(const json &item, const std::string &table_id, Network &network) {
  for (const json &association : item.at("Associations")) {
    if (association.at("Main")) {
      find_by_id(network.vpcs, item.at("VpcId")).main_table = table_id;
    } else if (association.contains("SubnetId")) {
      find_by_id(network.subnets, association.at("SubnetId")).route_table = table_id;
    }
  }
}

// Gives the main table of the VPC to every subnet that is not connected to a table.
void use_main_tables(Network &network) {
  for (auto &[id, subnet] : network.subnets) {
    if (subnet.route_table.empty()) {
      subnet.route_table = find_by_id(network.vpcs, subnet.vpc).main_table;
    }
  }
}

// Adds the tables of RouteTables.json.
void add_route_tables(const json &list, Network &network) {
  for (const json &item : list) {
    const std::string id = item.at("RouteTableId");
    network.route_tables[id] = parse_route_table(item);
    connect_to_table(item, id, network);
    add_warnings(item, id, network);
  }
  use_main_tables(network);
}

// Adds the servers of one reservation. Their network cards are in another file.
void add_instances(const json &list, Network &network) {
  for (const json &item : list) {
    Server server;
    server.name = find_name(item);
    server.running = item.at("State").at("Name") == "running";
    const std::string id = item.at("InstanceId");
    network.servers[id] = server;
  }
}

// Adds the servers of Reservations.json.
void add_servers(const json &list, Network &network) {
  for (const json &reservation : list) {
    add_instances(reservation.at("Instances"), network);
  }
}

// Checks that everything a card refers to is in the input, so the next steps can follow
// every id.
void check_card(const NetworkInterface &card, Network &network) {
  const Subnet &subnet = find_by_id(network.subnets, card.subnet);
  find_by_id(network.route_tables, subnet.route_table);
  find_by_id(network.network_acls, subnet.network_acl);
  for (const std::string &group : card.security_groups) {
    find_by_id(network.security_groups, group);
  }
}

// Adds the cards of NetworkInterfaces.json to their servers. A card that does not belong to
// a server is skipped.
void add_network_interfaces(const json &list, Network &network) {
  for (const json &item : list) {
    const json attachment = item.value("Attachment", json::object());
    if (attachment.contains("InstanceId")) {
      const NetworkInterface card = parse_card(item);
      check_card(card, network);
      Server &server = find_by_id(network.servers, attachment.at("InstanceId"));
      server.network_interfaces.push_back(card);
    }
  }
}

// Adds a fixed public address to the card that uses it.
void connect_address(const json &item, Server &server) {
  for (NetworkInterface &card : server.network_interfaces) {
    if (item.at("NetworkInterfaceId") == card.id) {
      card.public_addresses.insert(parse_address(item.at("PublicIp")));
    }
  }
}

// Adds the addresses of Addresses.json. An address that no server uses is skipped.
void add_addresses(const json &list, Network &network) {
  for (const json &item : list) {
    const std::string server_id = item.value("InstanceId", "");
    if (!server_id.empty()) {
      Server &server = find_by_id(network.servers, server_id);
      connect_address(item, server);
    }
  }
}

// Adds all the files of one region. A file comes after the files that it refers to.
void add_region(const std::string &region, const RegionFiles &files, Network &network) {
  std::string file;  // the file that is being read, for the message of an error
  try {
    add_vpcs(files.at(file = "Vpcs"), region, network);
    add_subnets(files.at(file = "Subnets"), network);
    add_internet_gateways(files.at(file = "InternetGateways"), network);
    add_security_groups(files.at(file = "SecurityGroups"), network);
    add_network_acls(files.at(file = "NetworkAcls"), network);
    add_route_tables(files.at(file = "RouteTables"), network);
    add_servers(files.at(file = "Reservations"), network);
    add_network_interfaces(files.at(file = "NetworkInterfaces"), network);
    add_addresses(files.at(file = "Addresses"), network);
  } catch (const std::exception &e) {
    throw InputError(region + "/" + file + ".json: " + e.what());
  }
}

}  // namespace

Network build_network(const Snapshot &snapshot) {
  Network network;
  for (const std::string &warning : snapshot.warnings) {
    network.warnings.insert(warning);
  }
  for (const auto &[region, files] : snapshot.regions) {
    add_region(region, files, network);
  }
  return network;
}

}  // namespace cii::io

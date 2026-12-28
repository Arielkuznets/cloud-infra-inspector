// The network that the engine analyzes: one class for each component.
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "cii/model/range.hpp"

namespace cii::model {

// One rule of a Security Group or of a network ACL.
struct Rule {
  Range addresses;    // the source, or the destination in an outbound rule
  Range protocols;    // the numbers of the protocols
  Range ports;        // the destination ports, or the types of ICMP messages
  bool allow = true;  // false if the rule blocks; only a network ACL has such rules
  int number = 0;     // the order of checking in a network ACL, from the smallest
};

// The rules that guard a server. A packet passes if at least one rule matches it.
struct SecurityGroup {
  std::vector<Rule> inbound;   // for traffic that comes in
  std::vector<Rule> outbound;  // for traffic that goes out
};

// The rules that guard a subnet. The first rule that matches a packet decides.
struct NetworkAcl {
  std::vector<Rule> inbound;   // for traffic that comes in
  std::vector<Rule> outbound;  // for traffic that goes out
};

// One row of a route table.
struct Route {
  Range destination;     // the addresses that the packet wants to reach
  std::string next_hop;  // the id of the component that gets the packet now
};

// Decides where the traffic that leaves a subnet goes. The smallest matching range wins.
struct RouteTable {
  std::vector<Route> routes;  // the order does not matter
};

// A private network in the cloud.
struct Vpc {
  std::string region;            // where the network is
  std::vector<Range> addresses;  // usually one range
  std::string main_table;        // the id of its main route table
};

// Connects a VPC to the internet.
struct InternetGateway {
  std::string vpc;  // the id of its VPC, or empty if it is not attached
};

// A part of a VPC. Its route table and its network ACL apply to every server in it.
struct Subnet {
  std::string vpc;          // the id of its VPC
  std::string route_table;  // the id of its route table
  std::string network_acl;  // the id of its network ACL
  Range addresses;
};

// A network card of a server.
struct NetworkInterface {
  std::string id;
  std::string subnet;                        // the id of its subnet
  std::vector<std::string> security_groups;  // the ids of its Security Groups
  std::set<std::uint32_t> private_addresses;
  std::set<std::uint32_t> public_addresses;  // empty if it has none
};

// A virtual server.
struct Server {
  std::string name;  // may be empty
  bool running = true;
  std::vector<NetworkInterface> network_interfaces;  // usually one
};

// Everything that was read from the input. The key of every map is the id of the component.
struct Network {
  std::map<std::string, Vpc> vpcs;
  std::map<std::string, Subnet> subnets;
  std::map<std::string, RouteTable> route_tables;
  std::map<std::string, InternetGateway> internet_gateways;
  std::map<std::string, SecurityGroup> security_groups;
  std::map<std::string, NetworkAcl> network_acls;
  std::map<std::string, Server> servers;
  std::set<std::string> warnings;  // what was not analyzed
};

}  // namespace cii::model

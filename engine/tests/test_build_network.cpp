// Unit tests for io/build_network.hpp: from the files of AWS to the network model.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "cii/io/build_network.hpp"
#include "cii/util/error.hpp"

namespace {

using cii::io::build_network;
using cii::io::RegionFiles;
using cii::io::Snapshot;
using cii::model::Network;
using cii::model::NetworkInterface;
using cii::model::Rule;
using cii::model::Subnet;
using cii::util::InputError;

// One server with a public address, and everything that it is connected to.
Snapshot small_input() {
  Snapshot snapshot;
  snapshot.regions["here"] = nlohmann::json::parse(R"({
    "Vpcs": [{"VpcId": "vpc-1", "CidrBlockAssociationSet": [{"CidrBlock": "10.0.0.0/16"}]}],
    "Subnets": [{"SubnetId": "subnet-1", "VpcId": "vpc-1", "CidrBlock": "10.0.1.0/24"}],
    "InternetGateways": [{"InternetGatewayId": "igw-1", "Attachments": [{"VpcId": "vpc-1"}]}],
    "SecurityGroups": [{"GroupId": "sg-1", "IpPermissionsEgress": [], "IpPermissions": [
      {"IpProtocol": "tcp", "FromPort": 3306, "ToPort": 3306,
       "IpRanges": [{"CidrIp": "0.0.0.0/0"}, {"CidrIp": "10.0.0.0/8"}]},
      {"IpProtocol": "icmp", "FromPort": 8, "ToPort": -1, "IpRanges": [{"CidrIp": "0.0.0.0/0"}]},
      {"IpProtocol": "50", "IpRanges": [{"CidrIp": "0.0.0.0/0"}]}]}],
    "NetworkAcls": [{"NetworkAclId": "acl-1", "Associations": [{"SubnetId": "subnet-1"}],
      "Entries": [
        {"Egress": false, "RuleNumber": 32767, "RuleAction": "deny",
         "Protocol": "-1", "CidrBlock": "0.0.0.0/0"},
        {"Egress": true, "RuleNumber": 100, "RuleAction": "allow",
         "Protocol": "-1", "CidrBlock": "0.0.0.0/0"},
        {"Egress": false, "RuleNumber": 100, "RuleAction": "allow",
         "Protocol": "6", "CidrBlock": "0.0.0.0/0", "PortRange": {"From": 443, "To": 443}},
        {"Egress": false, "RuleNumber": 101, "RuleAction": "allow",
         "Protocol": "-1", "Ipv6CidrBlock": "::/0"}]}],
    "RouteTables": [{"RouteTableId": "rtb-1", "VpcId": "vpc-1", "Associations": [{"Main": true}],
      "Routes": [
        {"DestinationCidrBlock": "0.0.0.0/0", "GatewayId": "igw-1"},
        {"DestinationCidrBlock": "10.9.0.0/16", "TransitGatewayId": "tgw-1"}]}],
    "Reservations": [{"Instances": [{"InstanceId": "i-1", "State": {"Name": "running"},
      "Tags": [{"Key": "Name", "Value": "database"}]}]}],
    "NetworkInterfaces": [
      {"NetworkInterfaceId": "eni-1", "SubnetId": "subnet-1", "Groups": [{"GroupId": "sg-1"}],
       "Attachment": {"InstanceId": "i-1"}, "Association": {"PublicIp": "198.51.100.1"},
       "PrivateIpAddresses": [
         {"PrivateIpAddress": "10.0.1.5", "Association": {"PublicIp": "198.51.100.1"}}]},
      {"NetworkInterfaceId": "eni-2", "SubnetId": "subnet-1", "Groups": [],
       "PrivateIpAddresses": []}],
    "Addresses": [
      {"PublicIp": "198.51.100.1", "InstanceId": "i-1", "NetworkInterfaceId": "eni-1"}]
  })")
                                 .get<RegionFiles>();
  return snapshot;
}

// The subnet has no table of its own, so it uses the main one.
TEST(BuildNetwork, IdsLeadFromAServerToTheInternet) {
  const Network network = build_network(small_input());
  const NetworkInterface &card = network.servers.at("i-1").network_interfaces.at(0);
  const Subnet &subnet = network.subnets.at(card.subnet);
  const std::string &next_hop = network.route_tables.at(subnet.route_table).routes.at(0).next_hop;
  EXPECT_EQ(network.internet_gateways.at(next_hop).vpc, subnet.vpc);
}

// The input has the same public address in three places.
TEST(BuildNetwork, AnAddressIsKeptOnce) {
  const Network network = build_network(small_input());
  EXPECT_EQ(network.servers.at("i-1").network_interfaces.at(0).public_addresses.size(), 1u);
}

TEST(BuildNetwork, EverySourceIsARuleOfItsOwn) {
  const Network network = build_network(small_input());
  const std::vector<Rule> &rules = network.security_groups.at("sg-1").inbound;
  ASSERT_EQ(rules.size(), 4u);
  EXPECT_EQ(rules[0].ports.first, 3306u);
  EXPECT_EQ(rules[1].ports.first, 3306u);
  EXPECT_EQ(rules[2].ports.last, 8u);  // ICMP: the type of the message
  EXPECT_EQ(rules[3].protocols.first, 50u);
}

TEST(BuildNetwork, AclRulesAreInTheOrderOfChecking) {
  const Network network = build_network(small_input());
  const std::vector<Rule> &rules = network.network_acls.at("acl-1").inbound;
  ASSERT_EQ(rules.size(), 2u);  // the IPv6 entry is not read
  EXPECT_EQ(rules[0].number, 100);
  EXPECT_FALSE(rules[1].allow);
}

TEST(BuildNetwork, WarnsAboutWhatIsNotAnalyzed) {
  const Network network = build_network(small_input());
  EXPECT_TRUE(network.warnings.contains("rtb-1: a route to a Transit Gateway is not analyzed"));
  EXPECT_TRUE(network.warnings.contains("acl-1: a rule for IPv6 addresses is not analyzed"));
}

TEST(BuildNetwork, AnErrorNamesTheFile) {
  Snapshot snapshot = small_input();
  snapshot.regions["here"]["NetworkInterfaces"][0]["SubnetId"] = "subnet-9";
  try {
    build_network(snapshot);
    FAIL() << "nothing was thrown";
  } catch (const InputError &e) {
    EXPECT_STREQ(e.what(), "here/NetworkInterfaces.json: subnet-9: this id is not in the input");
  }
}

}  // namespace

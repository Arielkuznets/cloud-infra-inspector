// Writes the network as JSON, for whoever reads the output of the engine.
#pragma once

#include <nlohmann/json.hpp>

#include "cii/model/network.hpp"

namespace cii::io {

// Turns the whole network into a JSON object: servers, subnets, VPCs and warnings.
nlohmann::json network_to_json(const model::Network &network);

}  // namespace cii::io

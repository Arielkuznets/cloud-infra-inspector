// Builds the network model from the files that were read.
#pragma once

#include "cii/io/snapshot.hpp"
#include "cii/model/network.hpp"

namespace cii::io {

// Puts the data of all the regions into one network.
model::Network build_network(const Snapshot &snapshot);

}  // namespace cii::io

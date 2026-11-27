#pragma once

#include <memory>
#include <vector>

namespace rb {
struct Sample { double rate=48000; std::vector<float> left,right; };
using Ref=std::shared_ptr<const Sample>;
}

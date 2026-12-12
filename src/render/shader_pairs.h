#pragma once
// Shader pair precompile (render.shader_pair_precompile): see shader_pairs.cpp.
#include <string>
#include <unordered_map>
#include <vector>

namespace lhpvr::shader_pairs {

void Install();    // after CreateDevice (d3dx9_41 is loaded by then)
void OnPresent();  // 10 s summary

// Pure helpers (unit-tested). Rules: vertex-source line -> pixel-source line.
using Rules = std::unordered_map<std::string, std::string>;
int Learn(const std::string& vs, const std::string& ps, Rules& rules);  // new/changed rules, -1 if line counts differ
void SplitLines(const std::string& s, std::vector<std::string>& out);  // on '\n', keeps '\r'
bool Predict(const std::string& vs, const Rules& rules, std::string& ps);  // false if no rule applied

}  // namespace lhpvr::shader_pairs

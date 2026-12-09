#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lhpvr {

// One float4 shader constant from a compiled shader's constant table (CTAB).
struct ShaderConstant {
    std::string name;
    uint16_t registerIndex = 0;  // first c# register
    uint16_t registerCount = 0;  // number of float4 registers
};

// Parse the CTAB comment block of D3D9 shader bytecode. Returns only
// float4-register constants (D3DXRS_FLOAT4). Empty if the table was stripped
// or the bytecode is malformed. Never reads past `sizeBytes`.
std::vector<ShaderConstant> ParseShaderConstantTable(const uint32_t* bytecode, size_t sizeBytes);

// Size in bytes of D3D9 shader bytecode (up to and including the END token),
// or 0 if no END token within `maxBytes`.
size_t ShaderBytecodeSize(const uint32_t* bytecode, size_t maxBytes);

}  // namespace lhpvr

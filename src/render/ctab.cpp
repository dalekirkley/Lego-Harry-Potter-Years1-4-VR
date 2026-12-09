#include "render/ctab.h"

#include <cstring>

namespace lhpvr {
namespace {
constexpr uint32_t kCommentOpcode = 0xFFFE;
constexpr uint32_t kEndToken = 0x0000FFFF;
constexpr uint32_t kCtabFourCC = 0x42415443;  // 'CTAB'
constexpr uint16_t kRegisterSetFloat4 = 2;

#pragma pack(push, 1)
struct CtabHeader {
    uint32_t size, creator, version, constants, constantInfo, flags, target;
};
struct CtabConstantInfo {
    uint32_t name;
    uint16_t registerSet, registerIndex, registerCount, reserved;
    uint32_t typeInfo, defaultValue;
};
#pragma pack(pop)
}  // namespace

size_t ShaderBytecodeSize(const uint32_t* code, size_t maxBytes) {
    const size_t maxTokens = maxBytes / 4;
    // Token 0 is the version; then instructions. Comments carry their length;
    // for plain instructions we only need to find END, which never occurs
    // inside comment payloads because we skip those.
    for (size_t i = 1; i < maxTokens; ++i) {
        const uint32_t t = code[i];
        if (t == kEndToken) return (i + 1) * 4;
        if ((t & 0xFFFF) == kCommentOpcode) i += (t >> 16) & 0x7FFF;
    }
    return 0;
}

std::vector<ShaderConstant> ParseShaderConstantTable(const uint32_t* code, size_t sizeBytes) {
    std::vector<ShaderConstant> out;
    const size_t tokens = sizeBytes / 4;
    for (size_t i = 1; i < tokens; ++i) {
        const uint32_t t = code[i];
        if (t == kEndToken) break;
        if ((t & 0xFFFF) != kCommentOpcode) continue;
        const size_t len = (t >> 16) & 0x7FFF;  // payload length in DWORDs
        if (i + 1 + len > tokens) break;
        if (len >= 1 + sizeof(CtabHeader) / 4 && code[i + 1] == kCtabFourCC) {
            const auto* base = reinterpret_cast<const uint8_t*>(&code[i + 2]);  // offsets are from here
            const size_t baseSize = (len - 1) * 4;
            CtabHeader h;
            std::memcpy(&h, base, sizeof(h));
            if (h.constantInfo > baseSize || h.constants > (baseSize - h.constantInfo) / sizeof(CtabConstantInfo))
                return out;
            for (uint32_t c = 0; c < h.constants; ++c) {
                CtabConstantInfo ci;
                std::memcpy(&ci, base + h.constantInfo + c * sizeof(ci), sizeof(ci));
                if (ci.registerSet != kRegisterSetFloat4 || ci.name >= baseSize) continue;
                const char* name = reinterpret_cast<const char*>(base + ci.name);
                const size_t nameLen = strnlen(name, baseSize - ci.name);
                if (nameLen == baseSize - ci.name) continue;  // unterminated
                out.push_back({std::string(name, nameLen), ci.registerIndex, ci.registerCount});
            }
            return out;
        }
        i += len;
    }
    return out;
}

}  // namespace lhpvr

#pragma once

namespace lhpvr {

enum class SettingType { Bool, Int, Float, Enum };

struct SettingDef {
    const char* key;
    SettingType type;
    const char* defaultValue;  // text form, as it would appear in lhpvr.ini
    double min;                // Int/Float only
    double max;                // Int/Float only
    const char* enumValues;    // Enum only: "a|b|c"
};

}  // namespace lhpvr

// Pure text helpers for shader_pairs (in lhpvr_core so the unit tests reach them).
#include <string>
#include <vector>

#include "render/shader_pairs.h"

namespace lhpvr::shader_pairs {

// ---- pure helpers (unit-tested)
void SplitLines(const std::string& s, std::vector<std::string>& out) {
    out.clear();
    size_t a = 0;
    for (;;) {
        const size_t b = s.find('\n', a);
        if (b == std::string::npos) {
            out.emplace_back(s, a);
            return;
        }
        out.emplace_back(s, a, b - a);
        a = b + 1;
    }
}

int Learn(const std::string& vs, const std::string& ps, Rules& rules) {
    std::vector<std::string> a, b;
    SplitLines(vs, a);
    SplitLines(ps, b);
    if (a.size() != b.size()) return -1;
    int added = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] == b[i]) continue;
        auto it = rules.find(a[i]);
        if (it == rules.end()) {
            rules.emplace(a[i], b[i]);
            ++added;
        } else if (it->second != b[i]) {
            it->second = b[i];  // the newest pair wins
            ++added;
        }
    }
    return added;
}

bool Predict(const std::string& vs, const Rules& rules, std::string& ps) {
    std::vector<std::string> a;
    SplitLines(vs, a);
    ps.clear();
    ps.reserve(vs.size() + 256);
    bool changed = false;
    for (size_t i = 0; i < a.size(); ++i) {
        auto it = rules.find(a[i]);
        if (it != rules.end()) {
            ps += it->second;
            changed = true;
        } else {
            ps += a[i];
        }
        if (i + 1 < a.size()) ps += '\n';
    }
    return changed;
}

}  // namespace lhpvr::shader_pairs

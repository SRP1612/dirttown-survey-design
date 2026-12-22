#pragma once
#include "sentence.h"

// Match checked English templates with sequential slots. Preserve the original fields.
namespace l10n::notice_fields {
using View = std::string_view;
struct Rule { Message msg; View fields; };

inline bool Valid(View value, char type) {
    if (value.empty()) return false;
    if (type == 's') return true;
    if (type == 'l') return value.find_first_not_of(" 0123456789") == View::npos;
    if (type == 'u') {
        auto space = value.find(' ');
        if (space == View::npos) return false;
        auto unit = value.substr(space+1);
        if (unit != "ft" && unit != "m" && unit != "ft2" && unit != "m2" && unit != "cm" && unit != "in") return false;
        value = value.substr(0, space);
    }
    return !value.empty() && value.find_first_not_of(type == 'd' ? "0123456789" : "0123456789.") == View::npos;
}

inline bool Fields(View raw, Rule rule, View (&args)[5]) {
    View pattern(rule.msg.text[0]);
    for (size_t i = 0; i < rule.fields.size(); ++i) {
        auto slot = pattern.find('{');
        if (slot == View::npos || !raw.starts_with(pattern.substr(0,slot))) return false;
        raw.remove_prefix(slot);
        pattern.remove_prefix(slot+3);
        auto delimiter = pattern.substr(0, pattern.find('{'));
        auto end = i+1 == rule.fields.size() ? raw.rfind(delimiter) : raw.find(delimiter);
        if (end == View::npos || !Valid(raw.substr(0,end), rule.fields[i])) return false;
        args[i] = raw.substr(0,end);
        raw.remove_prefix(end);
    }
    return raw == pattern;
}

} // namespace l10n::notice_fields

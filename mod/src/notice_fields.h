#pragma once
#include "sentence.h"

// Match checked English templates with sequential slots. Preserve the original fields.
namespace l10n::notice_fields {
using View = std::string_view;
struct Rule { Message msg; View fields; };

inline bool Valid(View value, char type) {
    if (value.empty()) return false;
    if (type == 's' || type == 'a' || type == 'r') return true;
    if (type == 'p') return value.size() > 1 && value.substr(1).find_first_not_of("0123456789") == View::npos;
    if (type == 'l') return value.find_first_not_of(" 0123456789") == View::npos;
    if (type == 'u') {
        auto space = value.find(' ');
        if (space == View::npos) return false;
        auto unit = value.substr(space+1);
        if (unit != "ft" && unit != "m" && unit != "ft2" && unit != "m2" && unit != "cm" && unit != "in" && unit != "km/h" && unit != "mph") return false;
        value = value.substr(0, space);
    }
    if (type != 'd' && (value.starts_with('+') || value.starts_with('-'))) value.remove_prefix(1);
    if (type != 'd') {
        auto dot = value.find('.');
        if (dot != View::npos) {
            if (!dot || dot+1 == value.size() || !Valid(value.substr(dot+1),'d')) return false;
            value = value.substr(0,dot);
        }
    }
    return !value.empty() && value.find_first_not_of("0123456789") == View::npos;
}

template<size_t N>
inline bool Fields(View raw, Rule rule, View (&args)[N]) {
    if (rule.fields.size() > N) return false;
    View pattern(rule.msg.text[0]);
    for (size_t i = 0; i < rule.fields.size(); ++i) {
        auto slot = pattern.find('{');
        if (slot == View::npos || !raw.starts_with(pattern.substr(0,slot))) return false;
        raw.remove_prefix(slot);
        pattern.remove_prefix(slot+3);
        auto delimiter = pattern.substr(0, pattern.find('{'));
        // A multi-sentence prefix (r) may contain the same punctuation as the separator.
        const bool last = i+1 == rule.fields.size() || rule.fields[i] == 'r';
        auto end = last ? raw.rfind(delimiter) : raw.find(delimiter);
        if (end == View::npos || !Valid(raw.substr(0,end), rule.fields[i])) return false;
        args[i] = raw.substr(0,end);
        raw.remove_prefix(end);
    }
    return raw == pattern;
}

} // namespace l10n::notice_fields

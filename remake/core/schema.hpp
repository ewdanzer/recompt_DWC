// The subset of JSON Schema the remake's data uses (docs/desenho-remake-especies-save.md, "Núcleo"): a schema that
// uses any other keyword is refused when it loads, so the subset does not grow without a test.
//   annotations: $schema, $id, title, description;  $defs, $ref ("#/$defs/<name>" only);
//   type (a name or a list: null, boolean, integer, string, array, object); required, properties,
//   additionalProperties (false only), items, enum, const, minimum, maximum, oneOf;
//   pattern, only "^[a-z][a-z0-9_]*$" (the IDs).
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace remake::core {

// Where (members joined by '.', items as [i]; the root is "") and which rule: "minimum 1", "type integer",
// "required to", "additionalProperties hp", "enum", "const", "pattern", "oneOf: no alternative matches".
struct SchemaError {
    std::string path;
    std::string rule;
};

class Schema {
public:
    // nullopt (and the keyword in `error`) for a keyword outside the subset, a pattern other than the IDs', or a $ref
    // that does not exist or only leads to $refs.
    static std::optional<Schema> load(const json::Value& schema, std::string& error);
    // The schema compiled in from remake/data/schema/<name>.schema.json.
    static std::optional<Schema> builtin(std::string_view name, std::string& error);

    std::vector<SchemaError> validate(const json::Value& doc) const;  // empty: valid

private:
    json::Value root_;
};

std::string describe(const std::vector<SchemaError>&);  // "species[3].care.max_satiety: minimum 1; ..."

}  // namespace remake::core

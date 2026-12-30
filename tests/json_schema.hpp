// A JSON SCHEMA CHECKED: the part of draft 2020-12 our own schemas are written in, over
// core/json_tree.hpp's tree. A keyword it does not know is a failure and never passed over, so a
// schema that grows one is not thought checked when it is not.
//
//   SchemaCheck check(schema);
//   check.run(document);          // check.faults: "/players/0/id: below the minimum 1"
//
// `strict` also names every member no `properties` of the schema has (but `x_...`, which anyone may
// add): what we write ourselves must be all in the schema, where a reader passes over the rest.
//
// ge:summary Test helper: a JSON document held to a JSON Schema (the keywords ours use)
// ge:keywords test json schema validate json-schema draft-2020-12 schema-check strict
// ge:skill testing replay
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/json_tree.hpp"

namespace ge::test {

class SchemaCheck {
 public:
  using Node = core::JsonNode;
  using Kind = Node::Kind;

  explicit SchemaCheck(const Node& schema, bool strict = false) : root_(schema), strict_(strict) {}

  std::vector<std::string> faults;

  bool run(const Node& doc) {
    faults.clear();
    std::set<std::string> known;
    check(root_, doc, "", faults, known);
    return faults.empty();
  }

 private:
  using Faults = std::vector<std::string>;
  using Known = std::set<std::string>;  // paths of members a `properties` has named

  static bool same(const Node& a, const Node& b) {
    return core::dump_json(a) == core::dump_json(b);
  }
  static std::string under(const std::string& at, const std::string& name) {
    std::string path = at;
    path += '/';
    path += name;
    return path;
  }
  static size_t characters(const std::string& s) {
    return static_cast<size_t>(std::count_if(
        s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xc0) != 0x80; }));
  }
  static bool is_type(const Node& v, const std::string& t) {
    if (t == "null") return v.kind == Kind::null;
    if (t == "boolean") return v.kind == Kind::boolean;
    if (t == "string") return v.kind == Kind::string;
    if (t == "array") return v.kind == Kind::array;
    if (t == "object") return v.kind == Kind::object;
    if (t == "number") return v.kind == Kind::number;
    return t == "integer" && v.kind == Kind::number && std::floor(v.number()) == v.number();
  }
  bool matches(const std::string& pattern, const std::string& s) {
    auto it = patterns_.find(pattern);
    if (it == patterns_.end()) it = patterns_.emplace(pattern, std::regex(pattern)).first;
    return std::regex_search(s, it->second);
  }

  // The number of `any` that hold, their named members added to `known`.
  int holding(const Node& any, const Node& v, const std::string& at, Known& known, Faults& why) {
    int n = 0;
    for (const Node& s : any.items) {
      Faults f;
      Known k;
      check(s, v, at, f, k);
      if (f.empty()) {
        n++;
        known.insert(k.begin(), k.end());
      } else {
        why.insert(why.end(), f.begin(), f.end());
      }
    }
    return n;
  }

  void check(const Node& schema, const Node& v, const std::string& at, Faults& out, Known& known) {
    const auto fault = [&](const std::string& what) { out.push_back(at + ": " + what); };
    const Node* properties = schema.find("properties");
    for (const auto& [key, s] : schema.members) {
      if (key == "$schema" || key == "$id" || key == "$defs" || key == "title" ||
          key == "description") {
        continue;
      }
      if (key == "$ref") {
        const std::string head = "#/$defs/";
        const Node* defs = root_.find("$defs");
        const Node* to =
            defs && s.text.starts_with(head) ? defs->find(s.text.substr(head.size())) : nullptr;
        if (to) {
          check(*to, v, at, out, known);
        } else {
          fault("the schema's $ref leads nowhere: " + s.text);
        }
      } else if (key == "type") {
        const bool ok = s.kind == Kind::array
                            ? std::any_of(s.items.begin(), s.items.end(),
                                          [&](const Node& t) { return is_type(v, t.text); })
                            : is_type(v, s.text);
        if (!ok) fault("not of type " + core::dump_json(s));
      } else if (key == "enum") {
        if (std::none_of(s.items.begin(), s.items.end(), [&](const Node& e) { return same(e, v); }))
          fault("not one of " + core::dump_json(s));
      } else if (key == "const") {
        if (!same(s, v)) fault("not " + core::dump_json(s));
      } else if (key == "pattern") {
        if (v.kind == Kind::string && !matches(s.text, v.text)) fault("not as " + s.text);
      } else if (key == "minLength") {
        if (v.kind == Kind::string && static_cast<double>(characters(v.text)) < s.number())
          fault("shorter than " + s.text);
      } else if (key == "minimum") {
        if (v.kind == Kind::number && v.number() < s.number()) fault("below the minimum " + s.text);
      } else if (key == "maximum") {
        if (v.kind == Kind::number && v.number() > s.number()) fault("above the maximum " + s.text);
      } else if (key == "maxProperties") {
        if (v.kind == Kind::object && static_cast<double>(v.members.size()) > s.number())
          fault("more than " + s.text + " members");
      } else if (key == "required") {
        for (const Node& r : s.items) {
          if (v.kind == Kind::object && !v.find(r.text)) fault("no " + r.text);
        }
      } else if (key == "properties") {
        for (const auto& [name, m] : v.members) {
          if (const Node* p = s.find(name)) {
            known.insert(under(at, name));
            check(*p, m, under(at, name), out, known);
          }
        }
      } else if (key == "additionalProperties") {
        for (const auto& [name, m] : v.members) {
          if (properties && properties->find(name)) continue;
          known.insert(under(at, name));
          check(s, m, under(at, name), out, known);
        }
      } else if (key == "propertyNames") {
        for (const auto& member : v.members) {
          Known none;
          check(s, Node::of_string(member.key), under(at, member.key), out, none);
        }
      } else if (key == "items") {
        for (size_t i = 0; i < v.items.size(); i++)
          check(s, v.items[i], under(at, std::to_string(i)), out, known);
      } else if (key == "allOf") {
        for (const Node& each : s.items) check(each, v, at, out, known);
      } else if (key == "anyOf" || key == "oneOf") {
        Faults why;
        const int n = holding(s, v, at, known, why);
        if (n == 0) out.insert(out.end(), why.begin(), why.end());
        if (n > 1 && key == "oneOf") fault("more than one of oneOf holds");
      } else {
        fault("a schema keyword this checker does not know: " + key);
      }
    }
    if (strict_ && at.empty() && &schema == &root_) unnamed(v, at, out, known);
  }

  static void unnamed(const Node& v, const std::string& at, Faults& out, const Known& known) {
    for (const auto& [name, m] : v.members) {
      if (name.starts_with("x_")) continue;
      const std::string path = under(at, name);
      if (!known.contains(path)) out.push_back(path + ": no such member in the schema");
      unnamed(m, path, out, known);
    }
    for (size_t i = 0; i < v.items.size(); i++)
      unnamed(v.items[i], under(at, std::to_string(i)), out, known);
  }

  const Node& root_;
  bool strict_ = false;
  std::map<std::string, std::regex> patterns_;
};

}  // namespace ge::test

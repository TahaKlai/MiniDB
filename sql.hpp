#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <map>
#include <stdexcept>
#include <variant>
#include <vector>
using namespace std;
using Key = int64_t;
using Value = variant<Key, string>;
using Row = vector<Value>;
using Id = uint32_t;
void check(bool ok, string msg = "Invalid SQL") {
  if (!ok)
    throw runtime_error(msg);
}
struct Column {
  string name;
  Id width;
};
struct Table {
  vector<Column> cols;
  Id root = 0;
  size_t index(string s) const {
    for (size_t i = 0; i < cols.size(); ++i)
      if (cols[i].name == s)
        return i;
    throw runtime_error("Unknown column " + s);
  }
  void validate(size_t i, const Value &v, bool writing = true) const {
    auto w = cols.at(i).width;
    check(bool(w) == holds_alternative<string>(v), "Wrong type");
    if (w && writing)
      check(get<string>(v).size() <= w, "TEXT exceeds byte limit");
  }
};
struct Condition {
  string name, op;
  Value val;
};
enum class Kind {
  Create,
  Insert,
  Select,
  Update,
  Delete,
  Begin,
  Commit,
  Rollback
};
struct Statement {
  Kind kind{};
  string table, order;
  Table schema;
  vector<string> projection;
  vector<Condition> filters, assign;
  vector<Row> rows;
  bool desc = false, explain = false, scan = false;
  uint64_t limit = UINT64_MAX;
};
bool letter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
struct Parser {
  vector<string> tokens;
  size_t pos = 0;
  explicit Parser(string s) {
    check(s.size() <= 1024 * 1024, "SQL too large");
    for (size_t i = 0; i < s.size();) {
      char c = s[i++];
      if (isspace((unsigned char)c))
        continue;
      string t(1, c);
      if (c == '\'') {
        while (true) {
          check(i < s.size(), "Unclosed string");
          char a = s[i++];
          if (a == '\'') {
            if (i == s.size() || s[i] != '\'')
              break;
            ++i;
          }
          t += a;
        }
      } else if (letter(c)) {
        while (i < s.size() && (letter(s[i]) || isdigit(s[i])))
          t += s[i++];
        for (char &a : t)
          a = tolower(a);
      } else if (isdigit(c) || c == '-') {
        while (i < s.size() && isdigit(s[i]))
          t += s[i++];
      } else if ((c == '<' || c == '>' || c == '!') && i < s.size() &&
                 s[i] == '=')
        t += s[i++];
      tokens.push_back(t);
    }
  }
  bool take(string s) {
    if (pos == tokens.size() || tokens[pos] != s)
      return false;
    ++pos;
    return true;
  }
  void need(string s) { check(take(s), "Expected " + s); }
  string next() {
    check(pos < tokens.size(), "Unexpected end");
    return tokens[pos++];
  }
  string name() {
    auto s = next();
    check(letter(s.front()) && s.size() <= 32, "Expected identifier");
    return s;
  }
  Key number() {
    auto s = next();
    Key n = 0;
    auto [p, e] = from_chars(s.data(), s.data() + s.size(), n);
    check(e == errc() && p == s.data() + s.size(),
          "Expected signed 64-bit integer");
    return n;
  }
  Value literal() {
    if (pos < tokens.size() && tokens[pos][0] == '\'')
      return next().substr(1);
    return number();
  }
  Statement parse() {
    Statement q;
    using enum Kind;
    if (take("begin"))
      q.kind = Begin;
    else if (take("commit"))
      q.kind = Commit;
    else if (take("rollback"))
      q.kind = Rollback;
    else if (take("create")) {
      need("table");
      q.kind = Create;
      q.table = name();
      need("(");
      do {
        auto n = name();
        for (auto &c : q.schema.cols)
          check(c.name != n, "Duplicate column");
        Id w = 0;
        if (take("integer")) {
          if (q.schema.cols.empty()) {
            need("primary");
            need("key");
          }
        } else {
          check(!q.schema.cols.empty(),
                "First column must be INTEGER PRIMARY KEY");
          need("text");
          need("(");
          auto len = number();
          check(len > 0 && len <= 2000, "TEXT width 1..2000");
          w = len;
          need(")");
        }
        q.schema.cols.push_back({n, w});
        check(q.schema.cols.size() <= 32);
      } while (take(","));
      need(")");
    } else if (take("insert")) {
      q.kind = Insert;
      need("into");
      q.table = name();
      need("values");
      do {
        need("(");
        Row r;
        do {
          r.push_back(literal());
        } while (take(","));
        need(")");
        q.rows.push_back(move(r));
      } while (take(","));
    } else {
      q.explain = take("explain");
      q.scan = take("scan");
      if (take("select")) {
        q.kind = Select;
        if (!take("*")) {
          do {
            q.projection.push_back(name());
          } while (take(","));
        }
        need("from");
        q.table = name();
      } else {
        check(!q.explain && !q.scan);
        if (take("update")) {
          q.kind = Update;
          q.table = name();
          need("set");
          do {
            auto n = name();
            need("=");
            q.assign.push_back({n, "=", literal()});
          } while (take(","));
        } else {
          need("delete");
          need("from");
          q.kind = Delete;
          q.table = name();
        }
      }
      if (take("where")) {
        do {
          auto n = name(), op = next();
          check(op == "=" || op == "!=" || op == "<" || op == ">" ||
                    op == "<=" || op == ">=",
                "Invalid comparison");
          q.filters.push_back({n, op, literal()});
        } while (take("and"));
      }
      if (q.kind == Select) {
        if (take("order")) {
          need("by");
          q.order = name();
          q.desc = take("desc");
          if (!q.desc)
            take("asc");
        }
        if (take("limit")) {
          auto n = number();
          check(n >= 0);
          q.limit = n;
        }
      }
    }
    take(";");
    check(pos == tokens.size(), "Trailing SQL");
    return q;
  }
};
string quote(string s) {
  string out = "\"";
  for (unsigned char c : s) {
    if (c < 32) {
      char b[8];
      snprintf(b, sizeof b, "\\u%04x", c);
      out += b;
    } else {
      if (c == '"' || c == '\\')
        out += '\\';
      out += c;
    }
  }
  return out + '"';
}
string json(const Value &v) {
  return v.index() ? quote(get<string>(v)) : to_string(get<Key>(v));
}
bool matches(const Value &a, const Condition &c) {
  auto d = a <=> c.val;
  auto &o = c.op;
  return o == "="    ? d == 0
         : o == "!=" ? d != 0
         : o == "<"  ? d < 0
         : o == ">"  ? d > 0
         : o == "<=" ? d <= 0
                     : d >= 0;
}

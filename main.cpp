#include "storage.hpp"
#include <chrono>
#include <set>
#include <unistd.h>
struct Engine : Store {
  using Store::Store;
  string execute(Statement q) {
    using enum Kind;
    pages = 0;
    auto n = q.table;
    if (q.kind == Create) {
      check(!tables.contains(n), "Table exists");
      create(n, q.schema);
      return "{\"created\":" + quote(n) + "}";
    }
    check(tables.contains(n), "Unknown table");
    auto &t = tables.at(n);
    auto count = [](size_t x) { return "{\"affected\":" + to_string(x) + "}"; };
    if (q.kind == Insert) {
      for (auto &r : q.rows) {
        check(r.size() == t.cols.size(), "Column count");
        for (size_t i = 0; i < r.size(); i++)
          t.validate(i, r[i]);
        put(n, r);
      }
      return count(q.rows.size());
    }
    Key lo = INT64_MIN, hi = INT64_MAX;
    bool index = false;
    for (auto &c : q.filters) {
      auto i = t.index(c.name);
      t.validate(i, c.val, false);
      if (!i && !q.scan && c.op != "!=") {
        index = true;
        auto k = get<Key>(c.val);
        if (c.op == "=" || c.op[0] == '>')
          lo = max(lo, k + (c.op == ">" && k < INT64_MAX));
        if (c.op == "=" || c.op[0] == '<')
          hi = min(hi, k - (c.op == "<" && k > INT64_MIN));
      }
    }
    for (auto &c : q.assign) {
      auto i = t.index(c.name);
      check(i, "Primary key immutable");
      t.validate(i, c.val);
    }
    if (q.projection.empty())
      for (auto &c : t.cols)
        q.projection.push_back(c.name);
    vector<size_t> ids;
    string out = "{\"columns\":[";
    for (auto &s : q.projection) {
      if (!ids.empty())
        out += ',';
      ids.push_back(t.index(s));
      out += quote(s);
    }
    auto order = q.order.empty() ? 0 : t.index(q.order);
    vector<Row> found;
    size_t examined = 0;
    visit(n, lo, hi, [&](const Row &r) {
      ++examined;
      for (auto &c : q.filters)
        if (!matches(r[t.index(c.name)], c))
          return;
      found.push_back(r);
    });
    if (q.kind != Select) {
      for (auto &r : found) {
        if (q.kind == Delete)
          erase(n, get<Key>(r[0]));
        else {
          for (auto &c : q.assign)
            r[t.index(c.name)] = c.val;
          put(n, r, true);
        }
      }
      return count(found.size());
    }
    if (order || q.desc)
      stable_sort(found.begin(), found.end(), [&](auto &a, auto &b) {
        return q.desc ? a[order] > b[order] : a[order] < b[order];
      });
    if (found.size() > q.limit)
      found.resize(q.limit);
    out += "],\"rows\":[";
    for (auto &r : found) {
      if (out.back() == ']')
        out += ',';
      out += '[';
      for (auto i : ids) {
        if (out.back() != '[')
          out += ',';
        check(out.size() < 8388608, "Result too large, use LIMIT");
        out += json(r[i]);
      }
      out += ']';
    }
    return out + "],\"plan\":" +
           quote(!index     ? "Table scan"
                 : lo == hi ? "Primary point"
                            : "Primary range") +
           ",\"pages\":" + to_string(pages) +
           ",\"examined\":" + to_string(examined) +
           ",\"returned\":" + to_string(found.size()) + "}";
  }
  string state() {
    string out =
        "{\"active\":" + string(tx ? "true" : "false") + ",\"tables\":[";
    set<Id> seen;
    for (auto &[name, t] : tables) {
      if (out.back() == '}')
        out += ',';
      out += "{\"name\":" + quote(name) + ",\"columns\":[";
      for (auto &c : t.cols) {
        if (out.back() == '}')
          out += ',';
        out += "{\"name\":" + quote(c.name) + ",\"type\":" +
               quote(c.width ? "TEXT(" + to_string(c.width) + ")" : "INTEGER") +
               "}";
      }
      out += "],\"nodes\":[";
      Id expected = 0;
      int height = -1;
      auto walk = [&](auto &&self, Id id, Key low, Key high,
                      int level) -> void {
        check(id && level < 16 && seen.insert(id).second,
              "Duplicate or invalid child");
        auto a = node(id);
        auto &v = a.cells;
        if (!v.empty())
          check(v.front().k >= low && v.back().k <= high,
                "Separator violation");
        if (out.back() == '}')
          out += ',';
        out += "{\"id\":" + to_string(id) + ",\"level\":" + to_string(level) +
               ",\"leaf\":" + (a.leaf ? "true" : "false") +
               ",\"next\":" + to_string(a.next) +
               ",\"free\":" + to_string(block - 8 - a.encode().size()) +
               ",\"count\":" + to_string(v.size()) + ",\"keys\":" +
               quote(v.empty() ? "empty"
                               : to_string(v.front().k) + " … " +
                                     to_string(v.back().k)) +
               "}";
        if (a.leaf) {
          if (height != -1)
            check(expected == id && height == level, "Broken leaf chain");
          height = level;
          expected = a.next;
        } else {
          check(v.front().k == low, "Bad lower fence");
          for (size_t i = 0; i < v.size(); ++i)
            self(self, v[i].child(), v[i].k,
                 i + 1 < v.size() ? v[i + 1].k - 1 : high, level + 1);
        }
      };
      walk(walk, t.root, INT64_MIN, INT64_MAX, 0);
      check(!expected, "Invalid tail");
      out += "]}";
    }
    check(seen.size() + 1 == total, "Unreachable pages");
    return out + "]}";
  }

  bool tx = false;
  string run(string line) {
    using enum Kind;
    if (line == ".state")
      return state();
    auto q = Parser(line).parse();
    if (q.kind == Begin) {
      check(!tx, "Already active");
      tx = true;
      return "{\"transaction\":\"active\"}";
    }
    if (q.kind == Rollback) {
      check(tx, "No transaction");
      load();
      tx = false;
      return "{\"transaction\":\"rolled back\"}";
    }
    if (q.kind == Commit) {
      check(tx, "No transaction");
      tx = false;
      return commit("{\"transaction\":\"committed\"}");
    }
    auto saved = dirty;
    auto schema = tables;
    auto size = total;
    string out;
    try {
      auto start = chrono::steady_clock::now();
      out = execute(move(q));
      if (q.kind == Select) {
        out.pop_back();
        out += ",\"core_us\":" +
               to_string(chrono::duration_cast<chrono::microseconds>(
                             chrono::steady_clock::now() - start)
                             .count()) +
               "}";
      }
    } catch (...) {
      dirty = move(saved);
      tables = move(schema);
      total = size;
      throw;
    }
    if (!tx)
      return commit(out);
    return out;
  }
  string commit(string out) {
    try {
      flush();
    } catch (exception &e) {
      cerr << "Commit uncertain. Reopen database: " << e.what() << endl;
      _exit(2);
    }
    return out;
  }
};

int main(int argc, char **argv) try {
  Engine db(argc > 1 ? argv[1] : "mini.db");
  string s;
  while (true) {
    if (isatty(0))
      cout << "sql> ";
    if (!getline(cin, s))
      break;
    try {
      cout << db.run(s) << endl;
    } catch (exception &e) {
      cout << "{\"error\":" << quote(e.what()) << "}" << endl;
    }
  }
} catch (exception &e) {
  cerr << e.what() << endl;
  return 1;
}

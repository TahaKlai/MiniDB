#include "pager.hpp"
#include <optional>
struct Entry {
  Key k;
  Bytes value;
  Id child() const {
    check(value.size() == 4, "Bad child");
    return Reader{value}.num();
  }
};
Entry branch(Key k, Id id) {
  Bytes v;
  append(v, id);
  return {k, v};
}
struct Node {
  bool leaf = true;
  Id next = 0;
  vector<Entry> cells;
  size_t lower(Key k) const {
    return lower_bound(cells.begin(), cells.end(), k,
                       [](auto &a, Key b) { return a.k < b; }) -
           cells.begin();
  }
  size_t route(Key k) const {
    auto i = lower(k);
    if (i == cells.size() || cells[i].k != k) {
      check(i > 0, "Bad separator");
      --i;
    }
    return i;
  }
  Bytes encode() const {
    Bytes b = leaf ? "L" : "I";
    append(b, next);
    append(b, cells.size(), 2);
    size_t offset = 7 + 2 * cells.size();
    for (auto &e : cells) {
      append(b, offset, 2);
      offset += 10 + e.value.size();
    }
    for (auto &e : cells) {
      append(b, e.k, 8);
      field(b, e.value);
    }
    return b;
  }
};
struct Store : Pager {
  map<string, Table> tables;
  explicit Store(string path) : Pager(path) { load(); }
  void load() {
    tables.clear();
    dirty.clear();
    total = 1;
    if (!file.size())
      return;
    auto p = pin(0);
    Reader r{*p};
    check(r.str() == "MiniDB1", "Unknown format");
    total = r.num();
    check(total >= 1 && file.size() == total * block, "Invalid file length");
    for (auto i = r.num(); i; i--) {
      auto name = r.str();
      Table t;
      t.root = r.num();
      check(t.root && t.root < total, "Bad root");
      for (auto j = r.num(); j; j--)
        t.cols.push_back({r.str(), Id(r.num())});
      check(!t.cols.empty() && !t.cols.front().width &&
                tables.emplace(name, t).second,
            "Bad schema");
    }
  }
  void catalog() {
    Bytes b;
    field(b, "MiniDB1");
    append(b, total);
    append(b, tables.size());
    for (auto &[n, t] : tables) {
      field(b, n);
      append(b, t.root);
      append(b, t.cols.size());
      for (auto &c : t.cols) {
        field(b, c.name);
        append(b, c.width);
      }
    }
    stage(0, b);
  }
  void create(string n, Table t) {
    t.root = total++;
    stage(t.root, Node{}.encode());
    tables.emplace(n, t);
    catalog();
  }
  Node node(Id id) {
    auto p = pin(id);
    Reader r{*p};
    Node a;
    auto tag = r.num(1);
    check(tag == 'L' || tag == 'I', "Bad node");
    a.leaf = tag == 'L';
    a.next = r.num();
    auto count = r.num(2);
    check(count <= 340 && (a.leaf || count), "Bad slots");
    Reader data{*p, 7 + 2 * count};
    while (count--) {
      check(r.num(2) == data.at, "Bad slot");
      Key k = data.key();
      check(a.cells.empty() || a.cells.back().k < k, "Unsorted keys");
      a.cells.push_back({k, data.str()});
    }
    return a;
  }
  optional<Entry> change(Id id, const Entry &item, bool replace, bool remove,
                         int depth = 0) {
    check(depth < 16, "Invalid tree depth");
    auto a = node(id);
    auto &v = a.cells;
    if (a.leaf) {
      auto i = a.lower(item.k);
      bool exists = i < v.size() && v[i].k == item.k;
      check(exists == replace, exists ? "Duplicate key" : "Missing key");
      if (exists)
        v.erase(v.begin() + i);
      if (!remove)
        v.insert(v.begin() + i, item);
    } else {
      auto i = a.route(item.k);
      auto split = change(v[i].child(), item, replace, remove, depth + 1);
      if (!split)
        return {};
      v.insert(v.begin() + i + 1, *split);
    }
    auto b = a.encode();
    if (b.size() <= block - 8) {
      stage(id, move(b));
      return {};
    }
    size_t cut = 0, used = 7 + 2 * v.size();
    while (used < b.size() / 2) {
      used += 10 + v.at(cut++).value.size();
    }
    Node right{a.leaf, a.next, {v.begin() + cut, v.end()}};
    v.resize(cut);
    Id sibling = total++;
    if (a.leaf)
      a.next = sibling;
    stage(id, a.encode());
    stage(sibling, right.encode());
    return branch(right.cells.front().k, sibling);
  }
  void put(string n, const Row &row, bool replace = false) {
    Bytes b;
    for (size_t i = 1; i < row.size(); i++) {
      if (row[i].index())
        field(b, get<string>(row[i]));
      else
        append(b, get<Key>(row[i]), 8);
    }
    check(b.size() <= 1300, "Row payload exceeds 1300 bytes");
    auto &t = tables.at(n);
    auto before = total;
    auto split = change(t.root, {get<Key>(row[0]), b}, replace, false);
    if (split) {
      Node root{false, 0, {branch(INT64_MIN, t.root), *split}};
      t.root = total++;
      stage(t.root, root.encode());
    }
    if (total != before)
      catalog();
  }
  void erase(string n, Key k) {
    change(tables.at(n).root, {k, {}}, true, true);
  }
  template <class F> void visit(string n, Key lo, Key hi, F f) {
    auto &t = tables.at(n);
    Id id = t.root;
    Id hops = 0;
    bool leaves = false;
    while (id) {
      check(++hops < total, "Page cycle");
      auto a = node(id);
      if (!a.leaf) {
        check(!leaves, "Expected leaf");
        id = a.cells[a.route(lo)].child();
        continue;
      }
      leaves = true;
      for (auto &e : a.cells) {
        if (e.k < lo)
          continue;
        if (e.k > hi)
          return;
        Reader d{e.value};
        Row r{e.k};
        for (size_t i = 1; i < t.cols.size(); i++) {
          if (t.cols[i].width)
            r.emplace_back(d.str());
          else
            r.emplace_back(d.key());
          t.validate(i, r.back());
        }
        check(d.at == e.value.size(), "Invalid record");
        f(r);
        if (e.k == hi)
          return;
      }
      id = a.next;
    }
  }
};

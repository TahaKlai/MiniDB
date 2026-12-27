#include "sql.hpp"
struct Store {
  map<string, Table> tables;
  map<string, map<Key, Row>> data;
  size_t pages = 0;
  void create(string n, Table t) { tables.emplace(n, t); }
  void put(string n, Row r, bool replace = false) {
    auto k = get<Key>(r[0]);
    check(replace || !data[n].contains(k), "Duplicate key");
    data[n][k] = r;
  }
  void erase(string n, Key k) { data[n].erase(k); }
  template <class F> void visit(string n, Key lo, Key hi, F f) {
    for (auto &[k, r] : data[n])
      if (k >= lo && k <= hi)
        f(r);
  }
};

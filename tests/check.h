#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace check {
inline int &failures() { static int n = 0; return n; }
struct Entry { const char *name; std::function<void()> fn; };
inline std::vector<Entry> &registry() { static std::vector<Entry> r; return r; }
struct Registrar {
  Registrar(const char *name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};
}  // namespace check

#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      std::printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
      ++check::failures(); \
    } \
  } while (0)

#define CHECK_NEAR(a, b, eps) \
  do { \
    double _a = (a), _b = (b); \
    if (!(std::fabs(_a - _b) <= (eps))) { \
      std::printf("%s:%d: CHECK_NEAR failed: %s (%g) vs %s (%g)\n", __FILE__, __LINE__, #a, _a, #b, _b); \
      ++check::failures(); \
    } \
  } while (0)

#define TEST(name) \
  static void test_##name(); \
  static check::Registrar registrar_##name(#name, test_##name); \
  static void test_##name()

#ifndef CHECK_NO_MAIN
int main() {
  for (auto &e : check::registry()) {
    int before = check::failures();
    e.fn();
    std::printf("[%s] %s\n", check::failures() == before ? " ok " : "FAIL", e.name);
  }
  std::printf("%d failure(s)\n", check::failures());
  return check::failures() == 0 ? 0 : 1;
}
#endif

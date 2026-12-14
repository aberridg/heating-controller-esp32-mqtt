#pragma once
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
struct Test { const char *name; std::function<void()> run; };
inline std::vector<Test> &tests() { static std::vector<Test> t; return t; }
inline int failures = 0;
struct Add { Add(const char *n, std::function<void()> f) { tests().push_back({n, f}); } };
#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
#define TEST(name) static void JOIN(t_, __LINE__)(); static Add JOIN(a_, __LINE__)(name, JOIN(t_, __LINE__)); static void JOIN(t_, __LINE__)()
#define CHECK(x) do { if (!(x)) { failures++; printf("    FAILED line %d: %s\n", __LINE__, #x); } } while (0)
inline int runAll() {
  for (auto &t : tests()) { int before = failures; t.run(); printf("%s %s\n", failures == before ? "ok  " : "FAIL", t.name); }
  printf("%d tests, %d failed checks\n", (int)tests().size(), failures);
  return failures ? 1 : 0;
}

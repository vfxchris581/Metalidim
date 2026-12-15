#pragma once
// Minimal dependency-free test framework.
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace mt {
struct Test { const char* name; std::function<void()> fn; };
inline std::vector<Test>& registry() { static std::vector<Test> r; return r; }
struct Reg { Reg(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); } };
struct Failure { std::string msg; };
inline int& checks() { static int c = 0; return c; }

inline int runAll(int argc, char** argv) {
    std::string filter = argc > 1 ? argv[1] : "";
    int failed = 0, ran = 0;
    for (auto& t : registry()) {
        if (!filter.empty() && std::string(t.name).find(filter) == std::string::npos) continue;
        ++ran;
        try {
            t.fn();
            std::cout << "[ OK ] " << t.name << "\n";
        } catch (const Failure& f) {
            ++failed;
            std::cout << "[FAIL] " << t.name << "\n       " << f.msg << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[FAIL] " << t.name << "\n       exception: " << e.what() << "\n";
        }
    }
    std::cout << ran - failed << "/" << ran << " tests passed, " << checks() << " checks\n";
    return failed ? 1 : 0;
}
}  // namespace mt

#define MT_CAT2(a, b) a##b
#define MT_CAT(a, b) MT_CAT2(a, b)
#define TEST(name) \
    static void MT_CAT(test_, __LINE__)(); \
    static mt::Reg MT_CAT(reg_, __LINE__)(name, MT_CAT(test_, __LINE__)); \
    static void MT_CAT(test_, __LINE__)()
#define CHECK(cond) do { ++mt::checks(); if (!(cond)) { std::ostringstream _o; _o << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed"; throw mt::Failure{_o.str()}; } } while (0)
#define CHECK_MSG(cond, msg) do { ++mt::checks(); if (!(cond)) { std::ostringstream _o; _o << __FILE__ << ":" << __LINE__ << ": " << msg; throw mt::Failure{_o.str()}; } } while (0)
#define CHECK_EQ(a, b) do { ++mt::checks(); auto _a = (a); auto _b = (b); if (!(_a == _b)) { std::ostringstream _o; _o << __FILE__ << ":" << __LINE__ << ": " #a " == " #b " failed (" << _a << " vs " << _b << ")"; throw mt::Failure{_o.str()}; } } while (0)
#define CHECK_THROWS(expr) do { ++mt::checks(); bool _t = false; try { expr; } catch (...) { _t = true; } if (!_t) { std::ostringstream _o; _o << __FILE__ << ":" << __LINE__ << ": expected exception from " #expr; throw mt::Failure{_o.str()}; } } while (0)

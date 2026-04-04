// Unit tests for SmallVector<T,N>.
// Covers inline storage, heap growth, erase, swap, move, copy.
// Arena and FixedStr tests.

#include <catch2/catch_test_macros.hpp>
#include <polymarket/core/small_vector.hpp>
#include <polymarket/core/arena.hpp>
#include <polymarket/core/fixed_str.hpp>
#include <polymarket/types/gamma.hpp>
#include <cstdint>
#include <string>
#include <vector>

using namespace polymarket;

// ============================================================
// Basic construction / inline storage
// ============================================================

TEST_CASE("SmallVector default construction empty", "[containers][small_vector]") {
    SmallVector<int, 4> v;
    REQUIRE(v.empty());
    REQUIRE(v.size() == 0);
    REQUIRE(v.capacity() >= 4);
}

TEST_CASE("SmallVector push_back stays inline", "[containers][small_vector]") {
    SmallVector<int, 4> v;
    v.push_back(10);
    v.push_back(20);
    v.push_back(30);
    REQUIRE(v.size() == 3);
    REQUIRE(v[0] == 10);
    REQUIRE(v[1] == 20);
    REQUIRE(v[2] == 30);
    REQUIRE(v.is_inline());
}

TEST_CASE("SmallVector push_back at capacity boundary", "[containers][small_vector]") {
    SmallVector<int, 4> v;
    v.push_back(1); v.push_back(2); v.push_back(3); v.push_back(4);
    REQUIRE(v.size() == 4);
    REQUIRE(v.is_inline());
}

// ============================================================
// Heap growth (exceeding inline capacity)
// ============================================================

TEST_CASE("SmallVector grows to heap beyond N", "[containers][small_vector]") {
    SmallVector<int, 4> v;
    for (int i = 0; i < 8; ++i) v.push_back(i);
    REQUIRE(v.size() == 8);
    REQUIRE(!v.is_inline());
    for (int i = 0; i < 8; ++i) REQUIRE(v[i] == i);
}

TEST_CASE("SmallVector heap growth preserves values", "[containers][small_vector]") {
    SmallVector<int, 2> v;
    v.push_back(100);
    v.push_back(200);
    v.push_back(300); // triggers heap
    REQUIRE(v.size() == 3);
    REQUIRE(v[0] == 100);
    REQUIRE(v[1] == 200);
    REQUIRE(v[2] == 300);
}

TEST_CASE("SmallVector many elements", "[containers][small_vector]") {
    SmallVector<int, 4> v;
    for (int i = 0; i < 100; ++i) v.push_back(i);
    REQUIRE(v.size() == 100);
    for (int i = 0; i < 100; ++i) REQUIRE(v[i] == i);
}

// ============================================================
// emplace_back
// ============================================================

TEST_CASE("SmallVector emplace_back string", "[containers][small_vector]") {
    SmallVector<std::string, 2> v;
    v.emplace_back("hello");
    v.emplace_back("world");
    REQUIRE(v.size() == 2);
    REQUIRE(v[0] == "hello");
    REQUIRE(v[1] == "world");
}

TEST_CASE("SmallVector emplace_back triggers grow", "[containers][small_vector]") {
    SmallVector<std::string, 2> v;
    v.emplace_back("a");
    v.emplace_back("b");
    v.emplace_back("c"); // grow
    REQUIRE(v.size() == 3);
    REQUIRE(v[2] == "c");
}

// ============================================================
// initializer_list construction
// ============================================================

TEST_CASE("SmallVector initializer_list", "[containers][small_vector]") {
    SmallVector<int, 8> v{1, 2, 3, 4, 5};
    REQUIRE(v.size() == 5);
    REQUIRE(v[0] == 1);
    REQUIRE(v[4] == 5);
}

TEST_CASE("SmallVector initializer_list exceeds inline", "[containers][small_vector]") {
    SmallVector<int, 2> v{10, 20, 30, 40};
    REQUIRE(v.size() == 4);
    REQUIRE(v[3] == 40);
}

// ============================================================
// count constructor
// ============================================================

TEST_CASE("SmallVector count constructor", "[containers][small_vector]") {
    SmallVector<int, 4> v(3, 7);
    REQUIRE(v.size() == 3);
    REQUIRE(v[0] == 7);
    REQUIRE(v[1] == 7);
    REQUIRE(v[2] == 7);
}

TEST_CASE("SmallVector count constructor exceeds inline", "[containers][small_vector]") {
    SmallVector<int, 2> v(5, 0);
    REQUIRE(v.size() == 5);
}

// ============================================================
// range construction
// ============================================================

TEST_CASE("SmallVector range construction from vector", "[containers][small_vector]") {
    std::vector<int> src{1, 2, 3, 4, 5};
    SmallVector<int, 8> v(src.begin(), src.end());
    REQUIRE(v.size() == 5);
    REQUIRE(v[2] == 3);
}

// ============================================================
// erase
// ============================================================

TEST_CASE("SmallVector erase single element", "[containers][small_vector]") {
    SmallVector<int, 8> v{1, 2, 3, 4, 5};
    v.erase(v.begin() + 2); // erase 3
    REQUIRE(v.size() == 4);
    REQUIRE(v[0] == 1);
    REQUIRE(v[1] == 2);
    REQUIRE(v[2] == 4);
    REQUIRE(v[3] == 5);
}

TEST_CASE("SmallVector erase first element", "[containers][small_vector]") {
    SmallVector<int, 4> v{10, 20, 30};
    v.erase(v.begin());
    REQUIRE(v.size() == 2);
    REQUIRE(v[0] == 20);
    REQUIRE(v[1] == 30);
}

TEST_CASE("SmallVector erase last element", "[containers][small_vector]") {
    SmallVector<int, 4> v{10, 20, 30};
    v.erase(v.end() - 1);
    REQUIRE(v.size() == 2);
    REQUIRE(v[0] == 10);
    REQUIRE(v[1] == 20);
}

TEST_CASE("SmallVector erase second-to-last", "[containers][small_vector]") {
    SmallVector<int, 8> v{1, 2, 3, 4, 5};
    v.erase(v.end() - 2); // erase 4
    REQUIRE(v.size() == 4);
    REQUIRE(v[0] == 1);
    REQUIRE(v[3] == 5);
}

// ============================================================
// pop_back
// ============================================================

TEST_CASE("SmallVector pop_back", "[containers][small_vector]") {
    SmallVector<int, 4> v{1, 2, 3};
    v.pop_back();
    REQUIRE(v.size() == 2);
    REQUIRE(v.back() == 2);
}

// ============================================================
// front / back
// ============================================================

TEST_CASE("SmallVector front and back", "[containers][small_vector]") {
    SmallVector<int, 4> v{10, 20, 30};
    REQUIRE(v.front() == 10);
    REQUIRE(v.back() == 30);
}

// ============================================================
// clear
// ============================================================

TEST_CASE("SmallVector clear resets size", "[containers][small_vector]") {
    SmallVector<int, 4> v{1, 2, 3};
    v.clear();
    REQUIRE(v.empty());
    REQUIRE(v.size() == 0);
}

TEST_CASE("SmallVector clear then push_back works", "[containers][small_vector]") {
    SmallVector<int, 4> v{1, 2, 3};
    v.clear();
    v.push_back(99);
    REQUIRE(v.size() == 1);
    REQUIRE(v[0] == 99);
}

// ============================================================
// reserve
// ============================================================

TEST_CASE("SmallVector reserve below N stays inline", "[containers][small_vector]") {
    SmallVector<int, 8> v;
    v.reserve(4);
    REQUIRE(v.capacity() >= 8); // still inline
    v.push_back(1);
    REQUIRE(v.is_inline());
}

TEST_CASE("SmallVector reserve beyond N goes heap", "[containers][small_vector]") {
    SmallVector<int, 4> v;
    v.reserve(16);
    REQUIRE(v.capacity() >= 16);
    REQUIRE(!v.is_inline());
}

// ============================================================
// Move constructor / assignment
// ============================================================

TEST_CASE("SmallVector move constructor inline", "[containers][small_vector]") {
    SmallVector<int, 4> a{1, 2, 3};
    SmallVector<int, 4> b(std::move(a));
    REQUIRE(b.size() == 3);
    REQUIRE(b[0] == 1);
    REQUIRE(b[2] == 3);
}

TEST_CASE("SmallVector move constructor heap", "[containers][small_vector]") {
    SmallVector<int, 2> a{1, 2, 3, 4, 5};
    SmallVector<int, 2> b(std::move(a));
    REQUIRE(b.size() == 5);
    REQUIRE(b[4] == 5);
    REQUIRE(a.size() == 0);
}

TEST_CASE("SmallVector move assignment", "[containers][small_vector]") {
    SmallVector<int, 4> a{10, 20};
    SmallVector<int, 4> b{1, 2, 3};
    b = std::move(a);
    REQUIRE(b.size() == 2);
    REQUIRE(b[0] == 10);
    REQUIRE(b[1] == 20);
}

// ============================================================
// Copy constructor / assignment
// ============================================================

TEST_CASE("SmallVector copy constructor", "[containers][small_vector]") {
    SmallVector<int, 4> a{1, 2, 3};
    SmallVector<int, 4> b(a);
    REQUIRE(b.size() == 3);
    REQUIRE(b[0] == 1);
    // Modify original — copy must be independent
    a[0] = 99;
    REQUIRE(b[0] == 1);
}

TEST_CASE("SmallVector copy assignment", "[containers][small_vector]") {
    SmallVector<int, 4> a{10, 20};
    SmallVector<int, 4> b{1, 2, 3, 4};
    b = a;
    REQUIRE(b.size() == 2);
    REQUIRE(b[0] == 10);
}

// ============================================================
// swap
// ============================================================

TEST_CASE("SmallVector swap inline-inline", "[containers][small_vector]") {
    SmallVector<int, 4> a{1, 2};
    SmallVector<int, 4> b{3, 4, 5};
    a.swap(b);
    REQUIRE(a.size() == 3);
    REQUIRE(b.size() == 2);
    REQUIRE(a[0] == 3);
    REQUIRE(b[0] == 1);
}

TEST_CASE("SmallVector swap inline-heap", "[containers][small_vector]") {
    SmallVector<int, 2> a{1, 2};       // inline
    SmallVector<int, 2> b{3, 4, 5, 6}; // heap
    REQUIRE(a.is_inline());
    REQUIRE(!b.is_inline());
    a.swap(b);
    REQUIRE(a.size() == 4);  // was heap
    REQUIRE(b.size() == 2);  // was inline
    REQUIRE(a[0] == 3);
    REQUIRE(b[0] == 1);
}

TEST_CASE("SmallVector swap heap-heap", "[containers][small_vector]") {
    SmallVector<int, 2> a{1, 2, 3};
    SmallVector<int, 2> b{10, 20, 30, 40};
    a.swap(b);
    REQUIRE(a.size() == 4);
    REQUIRE(b.size() == 3);
    REQUIRE(a[3] == 40);
    REQUIRE(b[2] == 3);
}

// ============================================================
// Iterator interface
// ============================================================

TEST_CASE("SmallVector begin/end iteration", "[containers][small_vector]") {
    SmallVector<int, 4> v{2, 4, 6, 8};
    int sum = 0;
    for (auto x : v) sum += x;
    REQUIRE(sum == 20);
}

TEST_CASE("SmallVector const_iterator", "[containers][small_vector]") {
    const SmallVector<int, 4> v{1, 2, 3};
    int product = 1;
    for (auto x : v) product *= x;
    REQUIRE(product == 6);
}

// ============================================================
// SmallVector with std::string (non-trivial)
// ============================================================

TEST_CASE("SmallVector<string> push_back + grow", "[containers][small_vector]") {
    SmallVector<std::string, 2> v;
    v.push_back("one");
    v.push_back("two");
    v.push_back("three"); // heap growth
    v.push_back("four");
    REQUIRE(v.size() == 4);
    REQUIRE(v[0] == "one");
    REQUIRE(v[3] == "four");
}

TEST_CASE("SmallVector<string> erase middle", "[containers][small_vector]") {
    SmallVector<std::string, 4> v{"a", "b", "c", "d"};
    v.erase(v.begin() + 1);
    REQUIRE(v.size() == 3);
    REQUIRE(v[0] == "a");
    REQUIRE(v[1] == "c");
    REQUIRE(v[2] == "d");
}

TEST_CASE("SmallVector<string> move preserves heap", "[containers][small_vector]") {
    SmallVector<std::string, 2> a{"x", "y", "z"};
    SmallVector<std::string, 2> b(std::move(a));
    REQUIRE(b[0] == "x");
    REQUIRE(b[2] == "z");
    REQUIRE(a.empty());
}

// ============================================================
// Arena — allocation, string copy, absorb
// ============================================================

TEST_CASE("Arena copy_string zero-length", "[containers][arena]") {
    Arena a(64);
    auto sv = a.copy_string("");
    REQUIRE(sv.empty());
}

TEST_CASE("Arena multiple copy_string calls", "[containers][arena]") {
    Arena a(128);
    auto sv1 = a.copy_string("hello");
    auto sv2 = a.copy_string("world");
    REQUIRE(sv1 == "hello");
    REQUIRE(sv2 == "world");
    // Both still valid simultaneously
    REQUIRE(sv1[0] == 'h');
    REQUIRE(sv2[0] == 'w');
}

TEST_CASE("Arena allocate aligns to max_align", "[containers][arena]") {
    Arena a(256);
    auto* p1 = a.allocate(3);
    auto* p2 = a.allocate(1);
    REQUIRE(p1 != nullptr);
    REQUIRE(p2 != nullptr);
    // Default alignment is alignof(std::max_align_t)
    constexpr auto align = alignof(std::max_align_t);
    REQUIRE(reinterpret_cast<uintptr_t>(p1) % align == 0);
    REQUIRE(reinterpret_cast<uintptr_t>(p2) % align == 0);
}

TEST_CASE("Arena used/remaining tracking", "[containers][arena]") {
    Arena a(64);
    REQUIRE(a.used() == 0);
    REQUIRE(a.remaining() == 64);
    a.copy_string("test"); // 4 bytes + alignment
    REQUIRE(a.used() > 0);
    REQUIRE(a.remaining() < 64);
}

// ============================================================
// FixedStr — additional coverage
// ============================================================

TEST_CASE("FixedStr default construction is empty", "[containers][fixed_str]") {
    FixedStr<32> fs;
    REQUIRE(fs.size() == 0);
    REQUIRE(fs.empty());
}

TEST_CASE("FixedStr equality comparison", "[containers][fixed_str]") {
    FixedStr<10> a("hello");
    FixedStr<10> b("hello");
    FixedStr<10> c("world");
    REQUIRE(a == b);
    REQUIRE(a != c);
}

TEST_CASE("FixedStr string_view conversion", "[containers][fixed_str]") {
    FixedStr<20> fs("polymarket");
    std::string_view sv = fs;
    REQUIRE(sv == "polymarket");
    REQUIRE(sv.size() == 10);
}

TEST_CASE("FixedStr copy/assign", "[containers][fixed_str]") {
    FixedStr<16> a("original");
    FixedStr<16> b = a;
    REQUIRE(std::string_view(b) == "original");
    a = std::string_view("changed");
    REQUIRE(std::string_view(a) == "changed");
    REQUIRE(std::string_view(b) == "original"); // b unchanged
}

// ============================================================
// FixedStr — mutation: push_back, resize, clear
// ============================================================

TEST_CASE("FixedStr push_back appends characters", "[containers][fixed_str]") {
    FixedStr<8> fs("hi");
    fs.push_back('!');
    REQUIRE(fs.size() == 3);
    REQUIRE(std::string_view(fs) == "hi!");
}

TEST_CASE("FixedStr push_back at capacity is silent noop", "[containers][fixed_str]") {
    FixedStr<3> fs("abc");
    REQUIRE(fs.size() == 3);
    fs.push_back('X');  // silent drop — full
    REQUIRE(fs.size() == 3);
    REQUIRE(std::string_view(fs) == "abc");
}

TEST_CASE("FixedStr push_back when not full", "[containers][fixed_str]") {
    FixedStr<3> fs("ab");
    fs.push_back('c');
    REQUIRE(fs.size() == 3);
    REQUIRE(std::string_view(fs) == "abc");
}

TEST_CASE("FixedStr mutable iteration", "[containers][fixed_str]") {
    FixedStr<8> fs("hello");
    for (char& c : fs) c = static_cast<char>(c + 0);  // identity: exercises non-const begin/end
    REQUIRE(std::string_view(fs) == "hello");
}

TEST_CASE("FixedStr resize expand fills with zero", "[containers][fixed_str]") {
    FixedStr<8> fs("hi");
    fs.resize(5);
    REQUIRE(fs.size() == 5);
    REQUIRE(fs[0] == 'h');
    REQUIRE(fs[1] == 'i');
    REQUIRE(fs[2] == '\0');
}

TEST_CASE("FixedStr resize shrink", "[containers][fixed_str]") {
    FixedStr<8> fs("hello");
    fs.resize(3);
    REQUIRE(fs.size() == 3);
    REQUIRE(std::string_view(fs) == "hel");
}

TEST_CASE("FixedStr resize beyond capacity clamps to N", "[containers][fixed_str]") {
    FixedStr<4> fs("ab");
    fs.resize(100);   // clamped to 4
    REQUIRE(fs.size() == 4);
}

TEST_CASE("FixedStr clear then push_back works", "[containers][fixed_str]") {
    FixedStr<8> fs("test");
    fs.clear();
    REQUIRE(fs.empty());
    fs.push_back('X');
    REQUIRE(fs.size() == 1);
    REQUIRE(fs[0] == 'X');
}

// ============================================================
// FixedStr — conversions: str(), c_str()
// ============================================================

TEST_CASE("FixedStr str() returns std::string copy", "[containers][fixed_str]") {
    FixedStr<16> fs("hello");
    std::string s = fs.str();
    REQUIRE(s == "hello");
    REQUIRE(s.size() == 5);
}

TEST_CASE("FixedStr c_str() is null-terminated", "[containers][fixed_str]") {
    FixedStr<16> fs("world");
    const char* p = fs.c_str();
    REQUIRE(std::string(p) == "world");
    REQUIRE(p[5] == '\0');
}

// ============================================================
// FixedStr — capacity(), max_size()
// ============================================================

TEST_CASE("FixedStr capacity() and max_size() return N", "[containers][fixed_str]") {
    REQUIRE(FixedStr<32>::capacity() == 32);
    REQUIRE(FixedStr<32>::max_size() == 32);
    REQUIRE(FixedStr<16>::capacity() == 16);
    REQUIRE(FixedStr<8>::max_size() == 8);
}

// ============================================================
// FixedStr — mutable iterators (end())
// ============================================================

TEST_CASE("FixedStr mutable begin/end span correct range", "[containers][fixed_str]") {
    FixedStr<8> fs("abc");
    auto* b = fs.begin();
    auto* e = fs.end();
    REQUIRE(static_cast<std::ptrdiff_t>(e - b) == 3);
    *b = 'A';  // mutate via non-const begin
    REQUIRE(fs[0] == 'A');
    REQUIRE(std::string_view(fs) == "Abc");
}

TEST_CASE("FixedStr const begin/end iteration count", "[containers][fixed_str]") {
    const FixedStr<8> fs("xyz");
    int count = 0;
    for ([[maybe_unused]] auto c : fs) ++count;
    REQUIRE(count == 3);
}

// ============================================================
// FixedStr — three-way comparison (operator<=>)
// ============================================================

TEST_CASE("FixedStr operator<=> equal", "[containers][fixed_str]") {
    FixedStr<10> a("abc");
    FixedStr<10> b("abc");
    REQUIRE((a <=> b) == std::strong_ordering::equal);
}

TEST_CASE("FixedStr operator<=> less", "[containers][fixed_str]") {
    FixedStr<10> a("abc");
    FixedStr<10> b("abd");
    REQUIRE(a < b);
    REQUIRE(b > a);
}

// ============================================================
// FixedStr — truncation of long input
// ============================================================

TEST_CASE("FixedStr truncates input longer than N", "[containers][fixed_str]") {
    FixedStr<5> fs("hello world");  // truncated to "hello"
    REQUIRE(fs.size() == 5);
    REQUIRE(std::string_view(fs) == "hello");
}

// ============================================================
// FixedStr — std::hash specialization
// ============================================================

TEST_CASE("std::hash FixedStr equal strings have equal hashes", "[containers][fixed_str]") {
    FixedStr<16> a("hello");
    FixedStr<16> b("hello");
    std::hash<FixedStr<16>> h;
    REQUIRE(h(a) == h(b));
}

TEST_CASE("std::hash FixedStr different strings likely differ", "[containers][fixed_str]") {
    FixedStr<16> a("hello");
    FixedStr<16> c("world");
    std::hash<FixedStr<16>> h;
    REQUIRE(h(a) != h(c));
}

// ============================================================
// FixedStr — semantic type aliases
// ============================================================

TEST_CASE("Address FixedStr<42> works for Ethereum address", "[containers][fixed_str]") {
    Address addr("0xabcdef1234567890abcdef1234567890abcdef12");
    REQUIRE(addr.size() == 42);
    REQUIRE(std::string_view(addr).starts_with("0x"));
}

TEST_CASE("HexHash FixedStr<66> works for 32-byte hex hash", "[containers][fixed_str]") {
    HexHash hh("0xabcdef1234567890abcdef1234567890abcdef1234567890abcdef1234567890ab");
    REQUIRE(hh.size() == 66);
}

// ============================================================
// SmallVector<string,N> — non-trivial inline move
// ============================================================

TEST_CASE("SmallVector non-trivial inline move constructs each element", "[containers][small_vector]") {
    SmallVector<std::string, 4> src;
    src.push_back("hello");
    src.push_back("world");
    REQUIRE(src.size() == 2);

    SmallVector<std::string, 4> dst(std::move(src));
    REQUIRE(dst.size() == 2);
    REQUIRE(dst[0] == "hello");
    REQUIRE(dst[1] == "world");
    REQUIRE(src.size() == 0);  // source cleared
}

TEST_CASE("SmallVector non-trivial inline move assign clears source", "[containers][small_vector]") {
    SmallVector<std::string, 4> a;
    a.push_back("foo");
    a.push_back("bar");
    a.push_back("baz");

    SmallVector<std::string, 4> b(std::move(a));
    REQUIRE(b.size() == 3);
    REQUIRE(b[0] == "foo");
    REQUIRE(b[2] == "baz");
}

TEST_CASE("SmallVector non-trivial inline clear destructs elements", "[containers][small_vector]") {
    SmallVector<std::string, 4> v;
    v.push_back("one");
    v.push_back("two");
    v.clear();
    REQUIRE(v.size() == 0);
    REQUIRE(v.empty());
}

TEST_CASE("SmallVector<string,2> inline move non-trivial path", "[containers][small_vector]") {
    SmallVector<std::string, 2> src;
    src.push_back("alpha");
    REQUIRE(src.size() == 1);

    SmallVector<std::string, 2> dst(std::move(src));
    REQUIRE(dst.size() == 1);
    REQUIRE(dst[0] == "alpha");
    REQUIRE(src.size() == 0);
}

TEST_CASE("SmallVector<string,2> inline clear non-trivial path", "[containers][small_vector]") {
    SmallVector<std::string, 2> v;
    v.push_back("x");
    v.push_back("y");
    v.clear();
    REQUIRE(v.empty());
}

// ============================================================
// GammaMarket — accepting_orders(), neg_risk(), enable_order_book()
// ============================================================

TEST_CASE("GammaMarket accepting_orders flag", "[containers][gamma]") {
    GammaMarket m;
    REQUIRE(!m.accepting_orders());
    m.set_flag(GammaMarket::F_ACCEPTING_ORDERS, true);
    REQUIRE(m.accepting_orders());
    m.set_flag(GammaMarket::F_ACCEPTING_ORDERS, false);
    REQUIRE(!m.accepting_orders());
}

TEST_CASE("GammaMarket neg_risk flag", "[containers][gamma]") {
    GammaMarket m;
    REQUIRE(!m.neg_risk());
    m.set_flag(GammaMarket::F_NEG_RISK, true);
    REQUIRE(m.neg_risk());
}

TEST_CASE("GammaMarket enable_order_book flag", "[containers][gamma]") {
    GammaMarket m;
    REQUIRE(!m.enable_order_book());
    m.set_flag(GammaMarket::F_ENABLE_ORDER_BOOK, true);
    REQUIRE(m.enable_order_book());
}

TEST_CASE("GammaMarket has_flag and flag methods", "[containers][gamma]") {
    GammaMarket m;
    // Before setting, has_flag is false (flag not present in JSON)
    REQUIRE(!m.has_flag(GammaMarket::F_ACTIVE));
    m.set_flag(GammaMarket::F_ACTIVE, true);
    REQUIRE(m.has_flag(GammaMarket::F_ACTIVE));
    REQUIRE(m.flag(GammaMarket::F_ACTIVE));
    REQUIRE(m.active());
}

TEST_CASE("GammaMarket multiple flags independent", "[containers][gamma]") {
    GammaMarket m;
    m.set_flag(GammaMarket::F_ACTIVE, true);
    m.set_flag(GammaMarket::F_CLOSED, false);
    m.set_flag(GammaMarket::F_NEG_RISK, true);
    REQUIRE(m.active());
    REQUIRE(!m.closed());
    REQUIRE(m.neg_risk());
    REQUIRE(!m.enable_order_book());
}

// ============================================================
// SmallVector — additional grow/move coverage for new instantiations
// ============================================================

TEST_CASE("SmallVector<int,8> grows to heap", "[containers][small_vector]") {
    SmallVector<int, 8> v;
    for (int i = 0; i < 10; ++i) v.push_back(i);
    REQUIRE(v.size() == 10);
    REQUIRE(!v.is_inline());
    REQUIRE(v[9] == 9);
}

TEST_CASE("SmallVector<int,4> move from heap", "[containers][small_vector]") {
    SmallVector<int, 4> a;
    for (int i = 0; i < 8; ++i) a.push_back(i);
    REQUIRE(!a.is_inline());
    SmallVector<int, 4> b(std::move(a));
    REQUIRE(b.size() == 8);
    REQUIRE(b[0] == 0);
    REQUIRE(a.empty());
}

TEST_CASE("SmallVector<GammaTag,4> grows to heap", "[containers][small_vector]") {
    SmallVector<GammaTag, 4> v;
    for (int i = 0; i < 6; ++i) {
        GammaTag tag;
        tag.id = i;
        v.push_back(tag);
    }
    REQUIRE(v.size() == 6);
    REQUIRE(!v.is_inline());
    REQUIRE(v[0].id == 0);
}

TEST_CASE("SmallVector<string,4> push_back grows heap", "[containers][small_vector]") {
    SmallVector<std::string, 4> v;
    v.push_back("a"); v.push_back("b"); v.push_back("c"); v.push_back("d");
    v.push_back("e");  // triggers grow for non-trivially-copyable T
    REQUIRE(v.size() == 5);
    REQUIRE(!v.is_inline());
    REQUIRE(v[4] == "e");
}

TEST_CASE("SmallVector push_back(T&&) rvalue grow path", "[containers][small_vector]") {
    SmallVector<int, 2> v;
    int x = 10, y = 20, z = 30;
    v.push_back(std::move(x));
    v.push_back(std::move(y));
    v.push_back(std::move(z));  // size==capacity → rvalue grow path
    REQUIRE(v.size() == 3);
    REQUIRE(v[2] == 30);
}

TEST_CASE("SmallVector reserve() on non-int type", "[containers][small_vector]") {
    SmallVector<std::string, 4> v;
    v.reserve(16);
    REQUIRE(v.capacity() >= 16);
    REQUIRE(!v.is_inline());
}

TEST_CASE("SmallVector<int,8> double grow heap-to-heap", "[containers][small_vector]") {
    SmallVector<int, 8> v;
    for (int i = 0; i < 18; ++i) v.push_back(i);
    REQUIRE(v.size() == 18);
    REQUIRE(v[17] == 17);
}

TEST_CASE("SmallVector<int,8> move from heap", "[containers][small_vector]") {
    SmallVector<int, 8> a;
    for (int i = 0; i < 10; ++i) a.push_back(i);
    REQUIRE(!a.is_inline());
    SmallVector<int, 8> b(std::move(a));
    REQUIRE(b.size() == 10);
    REQUIRE(a.empty());
}

TEST_CASE("SmallVector<GammaTag,4> move from heap", "[containers][small_vector]") {
    SmallVector<GammaTag, 4> a;
    for (int i = 0; i < 6; ++i) {
        GammaTag tag;
        tag.id = i;
        a.push_back(tag);
    }
    REQUIRE(!a.is_inline());
    SmallVector<GammaTag, 4> b(std::move(a));
    REQUIRE(b.size() == 6);
    REQUIRE(a.empty());
}

TEST_CASE("SmallVector<int,4> rvalue push_back grow path", "[containers][small_vector]") {
    SmallVector<int, 4> v;
    for (int i = 0; i < 4; ++i) v.push_back(i);  // fill inline (lvalue push)
    int x = 99;
    v.push_back(std::move(x));  // size==capacity → rvalue grow path
    REQUIRE(v.size() == 5);
    REQUIRE(v[4] == 99);
}

TEST_CASE("SmallVector<int,8> rvalue push_back grow path", "[containers][small_vector]") {
    SmallVector<int, 8> v;
    for (int i = 0; i < 8; ++i) v.push_back(i);
    int y = 42;
    v.push_back(std::move(y));  // rvalue grow at cap=8
    REQUIRE(v.size() == 9);
    REQUIRE(v[8] == 42);
}

TEST_CASE("SmallVector<GammaTag,4> emplace_back grow path", "[containers][small_vector]") {
    SmallVector<GammaTag, 4> v;
    for (int i = 0; i < 4; ++i) {
        GammaTag tag;
        tag.id = i;
        v.push_back(tag);
    }
    GammaTag extra;
    extra.id = 99;
    v.emplace_back(extra);  // emplace_back when at capacity → triggers grow
    REQUIRE(v.size() == 5);
    REQUIRE(v[4].id == 99);
}

TEST_CASE("SmallVector<GammaTag,4> double grow heap-to-heap", "[containers][small_vector]") {
    SmallVector<GammaTag, 4> v;
    for (int i = 0; i < 18; ++i) {
        GammaTag tag;
        tag.id = i;
        v.push_back(tag);
    }
    REQUIRE(v.size() == 18);
    REQUIRE(v[17].id == 17);
}

TEST_CASE("SmallVector<string,4> move from heap", "[containers][small_vector]") {
    SmallVector<std::string, 4> a;
    for (int i = 0; i < 6; ++i) a.push_back("item" + std::to_string(i));
    REQUIRE(!a.is_inline());
    SmallVector<std::string, 4> b(std::move(a));
    REQUIRE(b.size() == 6);
    REQUIRE(a.empty());
}

TEST_CASE("SmallVector<int,8> inline move trivial path", "[containers][small_vector]") {
    // Inline (not heap) move for N=8: trivial memcpy path
    SmallVector<int, 8> a{10, 20, 30};
    REQUIRE(a.is_inline());
    SmallVector<int, 8> b(std::move(a));
    REQUIRE(b.size() == 3);
    REQUIRE(b[0] == 10);
    REQUIRE(a.size() == 0);
}

TEST_CASE("SmallVector<string,4> double grow heap-to-heap", "[containers][small_vector]") {
    SmallVector<std::string, 4> v;
    for (int i = 0; i < 10; ++i) v.push_back("s" + std::to_string(i));
    REQUIRE(v.size() == 10);
    REQUIRE(!v.is_inline());
}

TEST_CASE("SmallVector<GammaTag,4> rvalue push_back grow", "[containers][small_vector]") {
    SmallVector<GammaTag, 4> v;
    for (int i = 0; i < 4; ++i) {
        GammaTag t; t.id = i;
        v.push_back(t);
    }
    GammaTag extra; extra.id = 42;
    v.push_back(std::move(extra));  // rvalue push_back when full → grow via rvalue path
    REQUIRE(v.size() == 5);
    REQUIRE(v[4].id == 42);
}

TEST_CASE("SmallVector<string,4> emplace_back grow", "[containers][small_vector]") {
    SmallVector<std::string, 4> v;
    v.emplace_back("a"); v.emplace_back("b"); v.emplace_back("c"); v.emplace_back("d");
    v.emplace_back("e");  // emplace_back when at capacity → grow
    REQUIRE(v.size() == 5);
    REQUIRE(v[4] == "e");
}

TEST_CASE("SmallVector<int,2> double grow", "[containers][small_vector]") {
    SmallVector<int, 2> v;
    for (int i = 0; i < 6; ++i) v.push_back(i);
    REQUIRE(v.size() == 6);
    REQUIRE(v[5] == 5);
    REQUIRE(!v.is_inline());
}

TEST_CASE("SmallVector<int,8> reserve beyond capacity", "[containers][small_vector]") {
    SmallVector<int, 8> v;
    v.reserve(16);
    REQUIRE(v.capacity() >= 16);
    REQUIRE(!v.is_inline());
}

TEST_CASE("SmallVector<GammaTag,4> emplace_back no-grow", "[containers][small_vector]") {
    SmallVector<GammaTag, 4> v;
    GammaTag t;
    t.id = 7;
    v.emplace_back(t);
    REQUIRE(v.size() == 1);
    REQUIRE(v[0].id == 7);
}

TEST_CASE("FixedStr<16> const iteration", "[containers][fixed_str]") {
    const FixedStr<16> fs("hello world");
    int count = 0;
    for ([[maybe_unused]] char c : fs) ++count;
    REQUIRE(count == 11);
}

TEST_CASE("SmallVector<string,2> emplace_back 6-char string grow", "[containers][small_vector]") {
    SmallVector<std::string, 2> v;
    v.emplace_back("hello");
    v.emplace_back("world");
    v.emplace_back("third");  // triggers grow for emplace_back<const char[6]>
    REQUIRE(v.size() == 3);
    REQUIRE(v[2] == "third");
}

// ============================================================
// Arena — OOM and absorb edge cases
// ============================================================

TEST_CASE("Arena copy_string throws on exhaustion", "[containers][arena]") {
    Arena a(16);
    auto sv1 = a.copy_string("hello");
    REQUIRE(sv1 == "hello");
    REQUIRE_THROWS_AS(a.copy_string("this is way too long for the arena"), std::bad_alloc);
}

TEST_CASE("Arena absorb transfers old_blocks", "[containers][arena]") {
    Arena a(16);
    Arena b(16);
    Arena c(64);
    a.absorb(std::move(b));
    c.absorb(std::move(a));
    auto sv = c.copy_string("ok");
    REQUIRE(sv == "ok");
}

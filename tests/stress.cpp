// Randomised cross-check of sjtu::map against std::map, plus RB-invariant
// validation and an allocation balance check.  Local tooling only.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>
#include <string>
#include <iostream>
#include <new>

static long long alive_bytes = 0;
static long long alive_blocks = 0;

void *operator new(size_t n) {
    void *p = malloc(n + 16);
    if (!p) throw std::bad_alloc();
    *(size_t *)p = n;
    alive_bytes += n;
    ++alive_blocks;
    return (char *)p + 16;
}
void operator delete(void *p) noexcept {
    if (!p) return;
    char *base = (char *)p - 16;
    alive_bytes -= *(size_t *)base;
    --alive_blocks;
    free(base);
}
void operator delete(void *p, size_t) noexcept { operator delete(p); }
void *operator new[](size_t n) { return operator new(n); }
void operator delete[](void *p) noexcept { operator delete(p); }
void operator delete[](void *p, size_t) noexcept { operator delete(p); }

#include "map_dbg.hpp"

static unsigned long long seed = 998244353ULL;
static unsigned rnd() {
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return (unsigned)(seed >> 33);
}

static int failures = 0;
static void expect(bool cond, const char *what) {
    if (!cond) {
        printf("FAIL: %s\n", what);
        ++failures;
    }
}

// small keys -> lots of duplicate inserts / erases of existing keys
static void random_ops(int rounds, int key_space, bool validate_every) {
    sjtu::map<int, int> mine;
    std::map<int, int> ref;
    for (int i = 0; i < rounds; ++i) {
        int key = (int)(rnd() % key_space);
        int op = rnd() % 100;
        if (op < 45) {
            int v = (int)rnd();
            auto a = mine.insert(sjtu::pair<const int, int>(key, v));
            auto b = ref.insert(std::pair<const int, int>(key, v));
            expect(a.second == b.second, "insert flag");
            expect(a.first->first == b.first->first, "insert key");
            expect(a.first->second == b.first->second, "insert value");
        } else if (op < 60) {
            int v = (int)rnd();
            mine[key] = v;
            ref[key] = v;
        } else if (op < 85) {
            auto it = mine.find(key);
            auto rit = ref.find(key);
            expect((it == mine.end()) == (rit == ref.end()), "find agreement");
            if (rit != ref.end()) {
                mine.erase(it);
                ref.erase(rit);
            }
        } else if (op < 90) {
            expect(mine.count(key) == ref.count(key), "count");
        } else if (op < 95) {
            if (!ref.empty()) {
                // erase a random position reached by iterating
                size_t p = rnd() % ref.size();
                auto it = mine.begin();
                auto rit = ref.begin();
                for (size_t k = 0; k < p; ++k) { ++it; ++rit; }
                expect(it->first == rit->first, "walk key");
                mine.erase(it);
                ref.erase(rit);
            }
        } else {
            bool caught = false;
            try { mine.at(key); } catch (sjtu::index_out_of_bound &) { caught = true; }
            expect(caught == (ref.count(key) == 0), "at throws iff absent");
        }
        expect(mine.size() == ref.size(), "size");
        if (validate_every) expect(mine.validate(), "rb invariants");
    }
    expect(mine.validate(), "rb invariants (end)");
    // forward traversal
    auto it = mine.cbegin();
    for (auto rit = ref.begin(); rit != ref.end(); ++rit, ++it) {
        expect(it != mine.cend(), "forward length");
        expect(it->first == rit->first && it->second == rit->second, "forward content");
    }
    expect(it == mine.cend(), "forward end");
    // backward traversal
    if (!ref.empty()) {
        auto jt = mine.end();
        auto rjt = ref.end();
        while (rjt != ref.begin()) {
            --jt;
            --rjt;
            expect(jt->first == rjt->first && jt->second == rjt->second, "backward content");
        }
        expect(jt == mine.begin(), "backward begin");
    }
    // copy / assign independence
    sjtu::map<int, int> copy(mine), assigned;
    assigned = mine;
    assigned = assigned;
    expect(copy.size() == mine.size() && assigned.size() == mine.size(), "copy size");
    expect(copy.validate() && assigned.validate(), "copy invariants");
    while (!copy.empty()) copy.erase(copy.begin());
    expect(copy.size() == 0 && copy.begin() == copy.end(), "drained copy");
    expect(mine.size() == ref.size(), "original untouched");
    auto kt = assigned.cbegin();
    for (auto rit = ref.begin(); rit != ref.end(); ++rit, ++kt) {
        expect(kt->first == rit->first && kt->second == rit->second, "assigned content");
    }
}

static void iterator_stability() {
    sjtu::map<int, int> m;
    for (int i = 0; i < 2000; ++i) m[i] = i;
    // keep an iterator on every element, erase the others around it
    std::vector<sjtu::map<int, int>::iterator> its;
    for (auto it = m.begin(); it != m.end(); ++it) its.push_back(it);
    for (int i = 0; i < 2000; i += 2) {
        m.erase(m.find(i));
        expect(m.validate(), "invariants during odd erase");
    }
    for (int i = 1; i < 2000; i += 2) {
        expect(its[i]->first == i && its[i]->second == i, "iterator survived unrelated erases");
    }
    // erase(it++) sweep
    auto it = m.begin();
    while (it != m.end()) m.erase(it++);
    expect(m.empty(), "sweep emptied the map");
    expect(m.validate(), "invariants after sweep");

    // end() taken before any insertion still decrements to the last element
    sjtu::map<int, int> fresh;
    auto stale = fresh.end();
    for (int i = 0; i < 50; ++i) fresh.insert(sjtu::pair<const int, int>(i, i));
    expect((--stale)->first == 49, "stale end() decrements");

    // erase(it--) sweep
    auto back = --fresh.end();
    while (back != fresh.begin()) fresh.erase(back--);
    expect(fresh.size() == 1 && fresh.begin()->first == 0, "reverse sweep");
}

static void exception_and_edge_cases() {
    sjtu::map<int, int> m;
    int thrown = 0;
    try { ++m.end(); } catch (sjtu::invalid_iterator &) { ++thrown; }
    try { m.end()++; } catch (sjtu::invalid_iterator &) { ++thrown; }
    try { --m.begin(); } catch (sjtu::invalid_iterator &) { ++thrown; }
    try { m.begin()--; } catch (sjtu::invalid_iterator &) { ++thrown; }
    try { --m.cend(); } catch (sjtu::invalid_iterator &) { ++thrown; }
    try { m.erase(m.end()); } catch (sjtu::invalid_iterator &) { ++thrown; }
    try { m.at(1); } catch (sjtu::index_out_of_bound &) { ++thrown; }
    const sjtu::map<int, int> &cm = m;
    try { cm[1]; } catch (sjtu::index_out_of_bound &) { ++thrown; }
    expect(thrown == 8, "empty-map exceptions");

    m[1] = 1;
    thrown = 0;
    try { --m.begin(); } catch (sjtu::invalid_iterator &) { ++thrown; }
    try { ++m.end(); } catch (sjtu::invalid_iterator &) { ++thrown; }
    auto only = m.begin();
    try { ++only; } catch (...) { ++thrown; }        // must NOT throw: lands on end()
    expect(only == m.end(), "++last == end");
    sjtu::map<int, int> other;
    other[1] = 1;
    try { m.erase(other.begin()); ++thrown; } catch (sjtu::invalid_iterator &) {}
    expect(thrown == 2, "single element exceptions");

    // iterators of different maps never compare equal, even at end()
    expect(m.end() != other.end(), "distinct end()");
    expect(m.cend() != other.cend(), "distinct cend()");
    sjtu::map<int, int>::const_iterator c1 = m.end();
    expect(c1 == m.end() && m.end() == c1, "cross-type comparison");
    expect(!(c1 != m.end()), "cross-type comparison !=");

    // repeated clear is safe, and the map is reusable afterwards
    for (int i = 0; i < 5; ++i) m.clear();
    expect(m.empty() && m.begin() == m.end() && m.validate(), "cleared state");
    m[7] = 7;
    expect(m.size() == 1 && m.at(7) == 7 && m.validate(), "reuse after clear");
}

static void sequential_and_string_keys() {
    // sequential inserts are the worst case for an unbalanced tree
    sjtu::map<int, int> asc, desc;
    const int n = 200000;
    for (int i = 0; i < n; ++i) asc[i] = i;
    for (int i = n; i > 0; --i) desc[i] = i;
    expect(asc.validate() && desc.validate(), "sequential invariants");
    expect(asc.size() == (size_t)n && desc.size() == (size_t)n, "sequential size");
    long long sum = 0;
    for (auto it = asc.cbegin(); it != asc.cend(); ++it) sum += it->second;
    expect(sum == (long long)n * (n - 1) / 2, "sequential traversal");

    sjtu::map<std::string, int> s;
    std::map<std::string, int> r;
    for (int i = 0; i < 20000; ++i) {
        char buf[16];
        sprintf(buf, "k%d", (int)(rnd() % 5000));
        s[buf] = i;
        r[buf] = i;
    }
    expect(s.size() == r.size() && s.validate(), "string keys");
    auto it = s.cbegin();
    for (auto rit = r.begin(); rit != r.end(); ++rit, ++it) {
        expect(it->first == rit->first && it->second == rit->second, "string content");
    }
}

int main() {
    random_ops(20000, 64, true);
    random_ops(20000, 4096, true);
    random_ops(200000, 100000, false);
    iterator_stability();
    exception_and_edge_cases();
    sequential_and_string_keys();
    printf("failures: %d\n", failures);
    printf("alive blocks after all maps destroyed: %lld (bytes %lld)\n", alive_blocks, alive_bytes);
    return failures != 0;
}

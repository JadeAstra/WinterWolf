// Small sorted lists that stand in for std::map and std::set where the making of native code keeps many and copies them (0.10.00058): an empty
// std::map takes memory of its own in some libraries, and one for each instruction of a region, or seven for each step, made anew for every value
// followed through it, was a fifth of the time making the world generator's code took. The parts of the two that the passes use, with the same
// meaning, in the same order; a reference or an iterator lasts only until the next change.
#pragma once

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ww::native {

template <class Key, class Item, class KeyOf>
class FlatList {
protected:
    std::vector<Item> all_;
    auto place(const Key& k) {
        return std::lower_bound(all_.begin(), all_.end(), k, [](const Item& a, const Key& b) { return KeyOf{}(a) < b; });
    }
    auto place(const Key& k) const {
        return std::lower_bound(all_.begin(), all_.end(), k, [](const Item& a, const Key& b) { return KeyOf{}(a) < b; });
    }

public:
    using iterator = typename std::vector<Item>::iterator;
    using const_iterator = typename std::vector<Item>::const_iterator;
    iterator begin() { return all_.begin(); }
    iterator end() { return all_.end(); }
    const_iterator begin() const { return all_.begin(); }
    const_iterator end() const { return all_.end(); }
    bool empty() const { return all_.empty(); }
    size_t size() const { return all_.size(); }
    void clear() { all_.clear(); }
    iterator find(const Key& k) {
        const auto at = place(k);
        return at != all_.end() && !(k < KeyOf{}(*at)) ? at : all_.end();
    }
    const_iterator find(const Key& k) const {
        const auto at = place(k);
        return at != all_.end() && !(k < KeyOf{}(*at)) ? at : all_.end();
    }
    size_t count(const Key& k) const { return find(k) != all_.end() ? 1 : 0; }
    iterator erase(const_iterator at) { return all_.erase(at); }
    size_t erase(const Key& k) {
        const auto at = find(k);
        if (at == all_.end()) return 0;
        all_.erase(at);
        return 1;
    }
    bool operator==(const FlatList& o) const { return all_ == o.all_; }
};

struct FlatFirst {
    template <class P>
    const auto& operator()(const P& p) const { return p.first; }
};
struct FlatItself {
    template <class T>
    const T& operator()(const T& t) const { return t; }
};

template <class Key, class Value>
class FlatMap : public FlatList<Key, std::pair<Key, Value>, FlatFirst> {
public:
    Value& operator[](const Key& k) {
        auto at = this->place(k);
        if (at == this->all_.end() || k < at->first) at = this->all_.insert(at, std::pair<Key, Value>(k, Value{}));
        return at->second;
    }
    // (Nothing where the key is there already, as std::map's.)
    void emplace(const Key& k, const Value& v) {
        const auto at = this->place(k);
        if (at == this->all_.end() || k < at->first) this->all_.insert(at, std::pair<Key, Value>(k, v));
    }
    const Value& at(const Key& k) const {
        const auto found = this->find(k);
        if (found == this->end()) throw std::out_of_range("no such key");
        return found->second;
    }
};
template <class Key>
class FlatSet : public FlatList<Key, Key, FlatItself> {
public:
    void insert(const Key& k) {
        const auto at = this->place(k);
        if (at == this->all_.end() || k < *at) this->all_.insert(at, k);
    }
};

}  // namespace ww::native

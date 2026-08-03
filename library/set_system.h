#pragma once

#include <vector>
#include <numeric>
#include <cassert>
#include <unordered_map>
#include <memory>
#include <algorithm>

namespace cartocrow::set_visualization {
template <class Element, class Set>
class SetSystem {
  private:
    using ElementContainer = std::vector<std::shared_ptr<Element>>;
    using SetContainer = std::vector<std::shared_ptr<Set>>;

    ElementContainer m_elements;
    SetContainer m_sets;

public:
    struct Element_handle {
        std::shared_ptr<Element> ptr;
        size_t index;

        Element* operator->() const {
            return ptr.operator->();
        }

        Element& operator*() const {
            return *ptr;
        }

        bool operator==(const Element_handle& other) const {
            return index == other.index;
        }

        bool operator!=(const Element_handle& other) const {
            return index != other.index;
        }

        Element_handle(std::shared_ptr<Element> ptr, size_t index) : ptr(ptr), index(index) {};
    };
    struct Set_handle {
        std::shared_ptr<Set> ptr;
        size_t index;

        Set* operator->() const {
            return ptr.operator->();
        }

        bool operator==(const Set_handle& other) const {
            return index == other.index;
        }

        bool operator!=(const Set_handle& other) const {
            return index != other.index;
        }

        Set_handle(std::shared_ptr<Set> ptr, size_t index) : ptr(ptr), index(index) {};
    };

private:
    std::vector<std::vector<Set_handle>> m_elementToSets;
    std::vector<std::vector<Element_handle>> m_setsToElements;

public:
    SetSystem() {};

    void clear() {
        m_elements.clear();
        m_sets.clear();
        m_elementToSets.clear();
        m_setsToElements.clear();
    }

    const ElementContainer& elements() const {
        return m_elements;
    };

    const SetContainer& sets() const {
        return m_sets;
    };

    std::vector<Element_handle> elementHandles() const {
        std::vector<Element_handle> hs;
        hs.reserve(m_elements.size());
        for (int i = 0; i < m_elements.size(); ++i) {
            hs.emplace_back(m_elements[i], i);
        }
        return hs;
    }

    std::vector<Set_handle> setHandles() const {
        std::vector<Set_handle> hs;
        hs.reserve(m_sets.size());
        for (int i = 0; i < m_sets.size(); ++i) {
            hs.emplace_back(m_sets[i], i);
        }
        return hs;
    }

    Element_handle addElement(std::shared_ptr<Element> e) {
        m_elements.push_back(std::move(e));
        m_elementToSets.emplace_back();
        return Element_handle(m_elements.back(), m_elements.size() - 1);
    }

    Set_handle addSet(std::shared_ptr<Set> s) {
        m_sets.push_back(std::move(s));
        m_setsToElements.emplace_back();
        return Set_handle(m_sets.back(), m_sets.size() - 1);
    }

    void addElementToSet(Element_handle eh, Set_handle sh) {
        assert(eh.index < m_elements.size());
        assert(sh.index < m_sets.size());

        m_elementToSets[eh.index].push_back(sh);
        m_setsToElements[sh.index].push_back(eh);
    }

    const auto& setsOf(Element_handle eh) const {
        return m_elementToSets[eh.index];
    }

    const auto& elementsOf(Set_handle sh) const {
        return m_setsToElements[sh.index];
    }

    bool isElementOf(const Element_handle& eh, const Set_handle& sh) const {
        auto& sets = m_elementToSets[eh.index];
        for (auto cand : sets) {
            if (cand == sh) return true;
        }
        return false;
    }

    std::vector<Set_handle> commonSets(Element_handle h1, Element_handle h2) const {
        std::vector<Set_handle> common;

        auto sets1 = setsOf(h1);
        auto sets2 = setsOf(h2);

        for (auto set1 : sets1) {
            for (auto set2 : sets2) {
                if (set1.index > set2.index) continue;
                if (set1.index == set2.index) {
                    common.push_back(set1);
                }
            }
        }

        return common;
    }

    SetSystem<Set, Element> dual() const {
        SetSystem<Set, Element> t;

        t.m_elements = m_sets;
        t.m_sets = m_elements;

        t.m_elementToSets = m_setsToElements;
        t.m_setsToElements = m_elementToSets;

        return t;
    }

    SetSystem<Element, Set> sortedOnSetSize() const {
        SetSystem<Element, Set> copy;

        for (const auto& elmnt : m_elements) {
            copy.addElement(elmnt);
        }
        auto sortedSetHandles = setHandles();
        std::sort(sortedSetHandles.begin(), sortedSetHandles.end(), [this](const Set_handle& sh1, const Set_handle& sh2) { 
            return m_setsToElements[sh1.index].size() > m_setsToElements[sh2.index].size();
        });

        for (auto sh : sortedSetHandles) {
            auto newSh = copy.addSet(sh.ptr);
            for (const auto& elmnt : m_setsToElements[sh.index]) {
                copy.addElementToSet(elmnt, newSh); 
            }
        }

        return copy;
    }

    struct VectorHash {
        std::size_t operator()(const std::vector<Set_handle>& v) const {
            std::size_t h = 0;
            for (auto x : v) {
                h ^= std::hash<int>{}(x.index)+0x9e3779b9 + (h << 6) + (h >> 2);
            }
            return h;
        }
    };

    std::vector<std::vector<Element_handle>> zones() const {
        std::unordered_map<std::vector<Set_handle>, std::vector<Element_handle>, VectorHash> groups;

        for (int i = 0; i < m_elements.size(); ++i) {
            groups[m_elementToSets[i]].emplace_back(m_elements[i], i);
        }

        std::vector<std::vector<Element_handle>> result;
        result.reserve(groups.size());

        for (auto& [_, elems] : groups) {
            result.push_back(std::move(elems));
        }

        return result;
    }
};
}

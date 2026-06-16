#pragma once

#include <vector>
#include <numeric>
#include <cassert>
#include <unordered_map>

namespace cartocrow::set_visualization {
template <class Element, class Set>
class SetSystem {
  private:
    using ElementContainer = std::vector<Element>;
    using SetContainer = std::vector<Set>;

    ElementContainer m_elements;
    SetContainer m_sets;

public:
    using Element_handle = size_t;
    using Set_handle = size_t;

private:
    std::vector<std::vector<Set_handle>> m_elementToSets;
    std::vector<std::vector<Element_handle>> m_setsToElements;

public:
    SetSystem() {};

    const ElementContainer& elements() const {
        return m_elements;
    };

    const SetContainer& sets() const {
        return m_sets;
    };

    std::vector<Element_handle> elementHandles() const {
        std::vector<Element_handle> hs(m_elements.size());
        std::iota(hs.begin(), hs.end(), 0);
        return hs;
    }

    std::vector<Set_handle> setHandles() const {
        std::vector<Set_handle> hs(m_sets.size());
        std::iota(hs.begin(), hs.end(), 0);
        return hs;
    }

    Element_handle addElement(Element e) {
        m_elements.push_back(std::move(e));
        m_elementToSets.emplace_back();
        return m_elements.size() - 1;
    }

    Set_handle addSet(Set s) {
        m_sets.push_back(std::move(s));
        m_setsToElements.emplace_back();
        return m_sets.size() - 1;
    }

    void addElementToSet(Element_handle eh, Set_handle sh) {
        assert(eh < m_elements.size());
        assert(sh < m_sets.size());

        m_elementToSets[eh].push_back(sh);
        m_setsToElements[sh].push_back(eh);
    }

    const auto& setsOf(Element_handle eh) const {
        return m_elementToSets[eh];
    }

    const auto& elementsOf(Set_handle sh) const {
        return m_setsToElements[sh];
    }

    SetSystem<Set, Element> dual() {
        SetSystem<Set, Element> t;

        t.m_elements = m_sets;
        t.m_sets = m_elements;

        t.m_elementToSets = m_setsToElements;
        t.m_setsToElements = m_elementToSets;

        return t;
    }

    struct VectorHash {
        std::size_t operator()(const std::vector<Set_handle>& v) const {
            std::size_t h = 0;
            for (auto x : v) {
                h ^= std::hash<Set_handle>{}(x)+0x9e3779b9 + (h << 6) + (h >> 2);
            }
            return h;
        }
    };

    std::vector<std::vector<Element_handle>> zones() const {
        std::unordered_map<std::vector<Set_handle>,
            std::vector<Element_handle>,
            VectorHash> groups;

        for (Element_handle eh = 0; eh < m_elements.size(); ++eh) {
            groups[m_elementToSets[eh]].push_back(eh);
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

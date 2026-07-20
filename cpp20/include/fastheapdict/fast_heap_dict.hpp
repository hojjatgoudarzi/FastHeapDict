#pragma once

#include <fastheapdict/types.hpp>

#include <cassert>
#include <stdexcept>
#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fastheapdict {

/*
 * C++20 implementation of the FastHeapDict idea.
 *
 * The three permanent structures mirror the Python code:
 *
 *   slot_of_: key -> permanent slot
 *   pos_:     slot -> current heap index, or -1 after pop
 *   heap_:    binary min-heap entries {priority, key, slot}
 *
 * Bubble-up, bubble-down, and pop update pos_ by integer slot only.
 * They do not access slot_of_, so heap movement performs no key hashing.
 */

template <class Key, class Priority = Distance>
class FastHeapDict {
public:
    struct Node {
        Priority priority{};
        Key key{};
        std::size_t slot{};
    };

    [[nodiscard]] bool empty() const noexcept {
        return heap_.empty();
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return heap_.size();
    }

    void reserve(std::size_t n) {
        slot_of_.reserve(n);
        pos_.reserve(n);
        heap_.reserve(n);
    }

    void clear() {
        slot_of_.clear();
        pos_.clear();
        heap_.clear();
    }

    void insert_or_assign(const Key& key, Priority priority) {
        auto [it, inserted] = slot_of_.try_emplace(key, pos_.size());
        const std::size_t slot = it->second;

        if (inserted) {
            const int index = static_cast<int>(heap_.size());
            pos_.push_back(index);
            heap_.push_back(Node{priority, key, slot});
            bubble_up(index);
            return;
        }

        int index = pos_[slot];

        if (index < 0) {
            index = static_cast<int>(heap_.size());
            pos_[slot] = index;
            heap_.push_back(Node{priority, key, slot});
            bubble_up(index);
            return;
        }

        const Priority old_priority = heap_[static_cast<std::size_t>(index)].priority;

        if (priority == old_priority) {
            return;
        }

        heap_[static_cast<std::size_t>(index)].priority = priority;

        if (priority < old_priority) {
            bubble_up(index);
        } else {
            bubble_down(index);
        }
    }

    void decrease_key(const Key& key, Priority priority) {
        insert_or_assign(key, priority);
    }

    [[nodiscard]] const Node& top() const {
        if (heap_.empty()) {
            throw std::out_of_range("FastHeapDict::top(): empty priority queue");
        }
        return heap_.front();
    }

    Node pop() {
        if (heap_.empty()) {
            throw std::out_of_range("FastHeapDict::pop(): empty priority queue");
        }

        Node root = heap_.front();
        Node last = heap_.back();
        heap_.pop_back();

        pos_[root.slot] = -1;

        if (!heap_.empty()) {
            heap_.front() = std::move(last);
            pos_[heap_.front().slot] = 0;
            bubble_down(0);
        }

        return root;
    }

private:
    std::unordered_map<Key, std::size_t> slot_of_;
    std::vector<int> pos_;
    std::vector<Node> heap_;

    static constexpr int parent(int index) noexcept {
        return (index - 1) >> 1;
    }

    static constexpr int left_child(int index) noexcept {
        return (index << 1) + 1;
    }

    void bubble_up(int index) {
        Node item = std::move(heap_[static_cast<std::size_t>(index)]);
        const Priority priority = item.priority;

        while (index > 0) {
            const int p = parent(index);
            Node& parent_item = heap_[static_cast<std::size_t>(p)];

            if (parent_item.priority <= priority) {
                break;
            }

            heap_[static_cast<std::size_t>(index)] = std::move(parent_item);
            pos_[heap_[static_cast<std::size_t>(index)].slot] = index;
            index = p;
        }

        heap_[static_cast<std::size_t>(index)] = std::move(item);
        pos_[heap_[static_cast<std::size_t>(index)].slot] = index;
    }

    void bubble_down(int index) {
        const int size = static_cast<int>(heap_.size());
        Node item = std::move(heap_[static_cast<std::size_t>(index)]);
        const Priority priority = item.priority;
        const int first_leaf = size >> 1;

        while (index < first_leaf) {
            int child = left_child(index);
            const int right = child + 1;

            if (right < size &&
                heap_[static_cast<std::size_t>(right)].priority <
                heap_[static_cast<std::size_t>(child)].priority) {
                child = right;
            }

            if (priority <= heap_[static_cast<std::size_t>(child)].priority) {
                break;
            }

            heap_[static_cast<std::size_t>(index)] =
                std::move(heap_[static_cast<std::size_t>(child)]);
            pos_[heap_[static_cast<std::size_t>(index)].slot] = index;
            index = child;
        }

        heap_[static_cast<std::size_t>(index)] = std::move(item);
        pos_[heap_[static_cast<std::size_t>(index)].slot] = index;
    }
};


} // namespace fastheapdict

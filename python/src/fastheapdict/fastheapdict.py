"""
    FastHeapDict research benchmark suite.

    This module provides the implementation and reproducible experiments:

    Experiment 1: change the number of nodes.
    Experiment 2: change the density ratio.
    Experiment 3: compare FastHeapDict with alternative priority-queue implementations.
    Experiment 4: try more randomized dense stress-graph constructions.

"""

from __future__ import annotations

__author__ = "Hojjat Torabi Goudarzi"

from typing import Hashable


class FastHeapDict:
    """
        Indexed binary min-heap with very few hashing operations.

        The implementation uses exactly the three data structures in the project

        hint:

            (a) _slot: dict mapping key -> permanent slot in _pos
            (b) _pos: growing list mapping slot -> current heap index
             (-1 means the key was popped)
            (c) _heap: binary min-heap entries [priority, key, slot]

        Slots are never deleted. Bubble-up and bubble-down touch only _pos and
        _heap. They never hash a key or access _slot.
        
    """

    __slots__ = ("_slot", "_pos", "_heap")

    def __init__(self) -> None:
        self._slot: dict[Hashable, int] = {}
        self._pos: list[int] = []
        self._heap: list[list[object]] = []

    def __bool__(self) -> bool:
        return bool(self._heap)

    def __len__(self) -> int:
        return len(self._heap)

    def __setitem__(self, key: Hashable, priority: float) -> None:
        heap = self._heap
        pos = self._pos

        # setdefault combines lookup and insertion into one dictionary operation.
        # The hashing test confirms one key hash per set/update.
        # Existing slots are always less than len(pos), so equality with
        # candidate_slot means the key is new.
        
        candidate_slot = len(pos)
        slot = self._slot.setdefault(key, candidate_slot)

        if slot == candidate_slot:  # first insertion of this key
            index = len(heap)
            pos.append(index)
            heap.append([priority, key, slot])
            self._bubble_up(index)
            return

        index = pos[slot]
        if index < 0:   # reinsert a previously popped key, slot still exists
            index = len(heap)
            pos[slot] = index
            heap.append([priority, key, slot])
            self._bubble_up(index)
            return

        old_priority = heap[index][0]
        if priority == old_priority:
            return

        heap[index][0] = priority
        if priority < old_priority:
            self._bubble_up(index)
        else:
            self._bubble_down(index)

    def decrease_key(self, key: Hashable, priority: float) -> None:

        """
            Insert a key or update its priority, Dijkstra uses it to decrease priorities.

        """
        self[key] = priority

    def popitem(self) -> tuple[Hashable, float]:

        """
            Remove and return (key, minimum_priority).

        """
        heap = self._heap
        if not heap:
            raise KeyError("popitem(): empty priority queue")

        pos = self._pos
        root = heap[0]
        last = heap.pop()

        # Keep the permanent dict/list slot. Only mark it as outside the heap.
        pos[root[2]] = -1

        if heap:
            heap[0] = last
            pos[last[2]] = 0
            self._bubble_down(0)

        return root[1], root[0]

    def _bubble_up(self, index: int) -> None:

        # Hole method.  No dict access and therefore no hashing.
        heap = self._heap
        pos = self._pos
        item = heap[index]
        priority = item[0]

        while index:
            parent = (index - 1) >> 1
            parent_item = heap[parent]
            if parent_item[0] <= priority:
                break
            heap[index] = parent_item
            pos[parent_item[2]] = index
            index = parent

        heap[index] = item
        pos[item[2]] = index

    def _bubble_down(self, index: int) -> None:

        # Hole method.  No dict access and therefore no hashing.
        heap = self._heap
        pos = self._pos
        size = len(heap)
        item = heap[index]
        priority = item[0]
        first_leaf = size >> 1

        while index < first_leaf:
            left = (index << 1) + 1
            right = left + 1
            child = left
            child_item = heap[left]

            if right < size and heap[right][0] < child_item[0]:
                child = right
                child_item = heap[right]

            if priority <= child_item[0]:
                break

            heap[index] = child_item
            pos[child_item[2]] = index
            index = child

        heap[index] = item
        pos[item[2]] = index

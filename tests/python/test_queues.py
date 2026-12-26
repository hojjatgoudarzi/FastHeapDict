# Author = Hojjat T. Goudarzi

import math
import random

import fastheapdict as fhd
import pytest


@pytest.mark.parametrize("constructor,keys", [
    (lambda: fhd.FastHeapDict(priority_type="int"), list(range(-35, 35))),
    (lambda: fhd.FastHeapDict(key_type="str", priority_type="int"), [f"k-{i}" for i in range(70)]),
    (lambda: fhd.FastHeapDict(), list(range(-35, 35))),
    (lambda: fhd.FastHeapDict(key_type="str"), [f"k-{i}" for i in range(70)]),
    (lambda: fhd.DenseFastHeapDict(100, priority_type="int"), list(range(70))),
    (lambda: fhd.DenseFastHeapDict(100), list(range(70))),
])
def test_reference_map(constructor, keys):
    q = constructor()
    oracle = {}
    rng = random.Random(721)
    for _ in range(2500):
        key = rng.choice(keys)
        priority = rng.randrange(-1000, 1001)
        op = rng.randrange(7)
        if op == 0:
            assert q.insert(key, priority) == (key not in oracle)
            oracle.setdefault(key, priority)
        elif op == 1:
            assert q.insert_or_assign(key, priority) == (key not in oracle)
            oracle[key] = priority
        elif op == 2:
            assert q.erase(key) == (key in oracle)
            oracle.pop(key, None)
        elif op == 3:
            if key in oracle:
                q.update(key, priority)
                oracle[key] = priority
            else:
                with pytest.raises(KeyError):
                    q.update(key, priority)
        elif op == 4:
            if oracle:
                k, p = q.pop()
                assert p == min(oracle.values()) == oracle.pop(k)
            else:
                assert q.try_pop() is None
        elif op == 5:
            assert q.try_priority(key) == oracle.get(key)
        else:
            q.trim_if_sparse()
        assert len(q) == len(oracle)
        assert bool(q) == bool(oracle)
        assert q.check_invariants()
        if oracle:
            k, p = q.peek()
            assert p == min(oracle.values()) == oracle[k]
    q.clear_and_release()
    assert not q and q.check_invariants()


def test_mapping_and_integer_precision():
    q = fhd.FastHeapDict(priority_type="int")
    q[1] = 2**60 + 2
    q[2] = 2**60 + 1
    assert q.pop() == (2, 2**60 + 1)
    q.decrease_key(1, 5)
    q.increase_key(1, 6)
    assert q[1] == 6 and 1 in q
    with pytest.raises(ValueError):
        q.decrease_key(1, 6)
    with pytest.raises(ValueError):
        q.increase_key(1, 5)
    del q[1]
    for operation in (lambda: q[1], lambda: q.priority(1), lambda: q.__delitem__(1)):
        with pytest.raises(KeyError):
            operation()
    with pytest.raises(IndexError):
        q.pop()
    with pytest.raises(TypeError):
        q.insert(1, 1.25)


def test_invalid_types_and_values():
    with pytest.raises(ValueError):
        fhd.FastHeapDict(key_type="object")
    with pytest.raises(ValueError):
        fhd.DenseFastHeapDict(10, priority_type="decimal")
    q = fhd.FastHeapDict()
    for invalid in (math.nan,):
        with pytest.raises(ValueError):
            q.insert(1, invalid)
    assert not q
    with pytest.raises(IndexError):
        fhd.DenseFastHeapDict(3).insert(3, 1)
    with pytest.raises(TypeError):
        fhd.FastHeapDict(priority_type="int").insert(1, 2**70)

import pytest
from fastheapdict import FastHeapDict


def test_insert_update_and_pop_order():
    q = FastHeapDict()
    q["a"] = 5
    q["b"] = 2
    q.decrease_key("a", 1)
    assert q.popitem() == ("a", 1)
    assert q.popitem() == ("b", 2)
    assert not q


def test_reinsert_preserves_correct_behavior():
    q = FastHeapDict()
    q[1] = 3
    assert q.popitem() == (1, 3)
    q[1] = 2
    assert q.popitem() == (1, 2)


def test_empty_pop_raises_key_error():
    with pytest.raises(KeyError):
        FastHeapDict().popitem()

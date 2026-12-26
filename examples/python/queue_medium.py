# Author = Hojjat T. Goudarzi

from fastheapdict import FastHeapDict

# Smaller priorities run first; each job has exactly one live entry.
jobs = FastHeapDict(key_type="str", priority_type="int", capacity=8)
jobs.insert("report", 30)
jobs.insert("database", 10)
jobs.insert("backup", 40)
jobs.insert("cleanup", 25)

jobs.decrease_key("report", 5)
jobs.increase_key("database", 20)
jobs.erase("cleanup")
jobs["backup"] = 35

assert jobs.peek() == ("report", 5)
assert jobs["database"] == 20
assert not jobs.insert("report", 99)   # No overwrite on duplicate insert.

completed = []
while jobs:
    completed.append(jobs.pop())

assert completed == [("report", 5), ("database", 20), ("backup", 35)]
assert jobs.try_pop() is None
print(completed)

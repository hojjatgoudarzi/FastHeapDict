from fastheapdict import FastHeapDict

queue = FastHeapDict()
queue["task-a"] = 10
queue["task-b"] = 4
queue.decrease_key("task-a", 2)

while queue:
    print(queue.popitem())

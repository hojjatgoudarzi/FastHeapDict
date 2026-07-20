#include <fastheapdict/fast_heap_dict.hpp>
#include <iostream>
#include <string>

int main() {
    fastheapdict::FastHeapDict<std::string, double> queue;
    queue.insert_or_assign("task-a", 10.0);
    queue.insert_or_assign("task-b", 4.0);
    queue.decrease_key("task-a", 2.0);
    while (!queue.empty()) {
        const auto item = queue.pop();
        std::cout << item.key << ": " << item.priority << '\n';
    }
}

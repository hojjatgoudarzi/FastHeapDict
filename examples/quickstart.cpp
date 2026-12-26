// Author = Hojjat T. Goudarzi
#include <fastheapdict/fastheapdict.hpp>
#include <fastheapdict/search.hpp>
#include <iostream>

int main() {
    fastheapdict::FastHeapDict<int, int> q;
    q.insert(3, 20);
    q.decrease_key(3, 4);
    std::cout << q.pop().second << '\n';
    fastheapdict::graph::WeightedGraph g(3);
    g.add_edge(0, 1, 2);
    g.add_edge(1, 2, 3);
    const auto d = fastheapdict::search::dijkstra(g, 0);
    std::cout << d.distance[2] << '\n';
}

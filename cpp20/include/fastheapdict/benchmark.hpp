#pragma once

#include <fastheapdict/dijkstra.hpp>
#include <fastheapdict/graph_generator.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fastheapdict {

inline double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());

    const std::size_t n = values.size();
    if (n == 0U) {
        return 0.0;
    }

    if (n % 2U == 1U) {
        return values[n / 2U];
    }

    return 0.5 * (values[n / 2U - 1U] + values[n / 2U]);
}

inline std::string path_to_string(const std::vector<Vertex>& path) {
    std::ostringstream out;
    out << "[";

    for (std::size_t i = 0; i < path.size(); ++i) {
        if (i != 0U) {
            out << ", ";
        }
        out << path[i];
    }

    out << "]";
    return out.str();
}

inline std::string format_ratio(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << value << "x";
    return out.str();
}

/**
 * @brief Escape a string field according to ordinary CSV quoting rules.
 *
 * This is important for graph labels such as
 * "seed=11, n=1500, density=0.250000", which contain commas.
 */

inline std::string csv_escape(const std::string& value) {
    bool needs_quotes = false;

    for (char ch : value) {
        if (ch == ',' || ch == '"' || ch == '\n' || ch == '\r') {
            needs_quotes = true;
            break;
        }
    }

    if (!needs_quotes) {
        return value;
    }

    std::string escaped;
    escaped.reserve(value.size() + 2U);
    escaped.push_back('"');

    for (char ch : value) {
        if (ch == '"') {
            escaped.push_back('"');
        }
        escaped.push_back(ch);
    }

    escaped.push_back('"');
    return escaped;
}

class CsvWriter {
public:
    explicit CsvWriter(const std::string& filename) : file_(filename) {
        file_ << "experiment,graph_label,trial,method,n,edges,max_edges,"
              << "requested_density_ratio,actual_density_ratio,alpha_E_over_V2,"
              << "active_sinks,seconds,updates,pops,duplicate_pops,max_heap_size,distance,path\n";
    }

    void row(const std::string& experiment,
             const std::string& graph_label,
             int trial,
             const std::string& method,
             const GraphInfo& info,
             const Result& result) {
        file_ << csv_escape(experiment) << ","
              << csv_escape(graph_label) << ","
              << trial << ","
              << csv_escape(method) << ","
              << info.n << ","
              << info.edges << ","
              << info.max_edges << ","
              << std::fixed << std::setprecision(6)
              << info.requested_density_ratio << ","
              << info.actual_density_ratio << ","
              << info.alpha_e_over_v2 << ","
              << info.active_sinks << ","
              << std::setprecision(9)
              << result.seconds << ","
              << result.stats.updates << ","
              << result.stats.pops << ","
              << result.stats.duplicate_pops << ","
              << result.stats.max_heap_size << ","
              << result.distance << ","
              << csv_escape(path_to_string(result.path)) << "\n";
    }

private:
    std::ofstream file_;
};

inline void print_method_result_line(const std::string& method_name,
                                     double median_seconds,
                                     double duplicate_median,
                                     double fast_median) {
    const double speedup_vs_duplicate =
        (median_seconds > 0.0) ? (duplicate_median / median_seconds) : 0.0;

    const double time_vs_fast =
        (fast_median > 0.0) ? (median_seconds / fast_median) : 0.0;

    std::cout << "  " << std::left << std::setw(31) << method_name
              << " median=" << std::right << std::fixed << std::setprecision(6)
              << median_seconds << " s, speedup_vs_duplicate="
              << format_ratio(speedup_vs_duplicate)
              << ", time_vs_fast=" << format_ratio(time_vs_fast) << "\n";
}

inline void run_methods_on_graph(const std::string& experiment,
                                 const std::string& graph_label,
                                 const GeneratedGraph& generated,
                                 const std::vector<Method>& methods,
                                 int trials,
                                 CsvWriter& csv) {
    std::vector<std::vector<double>> times(methods.size());

    const Distance expected_d = expected_distance(generated.info);
    const std::vector<Vertex> expected_p = expected_path(generated.info);

    for (int trial = 1; trial <= trials; ++trial) {
        const std::size_t shift = static_cast<std::size_t>((trial - 1) % static_cast<int>(methods.size()));

        for (std::size_t step = 0; step < methods.size(); ++step) {
            const std::size_t index = (shift + step) % methods.size();
            const Method& method = methods[index];

            const Result result = method.run(generated.info.n, generated.edges);

            if (result.distance != expected_d || result.path != expected_p) {
                std::cerr << "Correctness failure in method " << method.name << "\n";
                std::cerr << "Expected distance: " << expected_d
                          << ", actual distance: " << result.distance << "\n";
                std::cerr << "Expected path: " << path_to_string(expected_p)
                          << ", actual path: " << path_to_string(result.path) << "\n";
                std::exit(1);
            }

            times[index].push_back(result.seconds);
            csv.row(experiment, graph_label, trial, method.name, generated.info, result);
        }
    }

    std::cout << "\n" << experiment << " | " << graph_label << "\n";
    std::cout << "V=" << generated.info.n
              << ", E=" << generated.info.edges
              << ", density=" << std::fixed << std::setprecision(4)
              << generated.info.actual_density_ratio
              << " of complete, alpha=E/V^2=" << generated.info.alpha_e_over_v2
              << ", active_sinks=" << generated.info.active_sinks << "\n";

    std::vector<double> medians(methods.size());
    for (std::size_t i = 0; i < methods.size(); ++i) {
        medians[i] = median(times[i]);
    }

    double fast_median = 0.0;
    double duplicate_median = 0.0;

    for (std::size_t i = 0; i < methods.size(); ++i) {
        if (methods[i].name == "FastHeapDict") {
            fast_median = medians[i];
        }
        if (methods[i].name == "std_priority_queue_duplicates") {
            duplicate_median = medians[i];
        }
    }

    for (std::size_t i = 0; i < methods.size(); ++i) {
        print_method_result_line(methods[i].name, medians[i], duplicate_median, fast_median);
    }
}

struct ProgramOptions {
    bool self_test{false};
    std::string experiments{"all"};
    std::string csv_path{"benchmark_results_cpp20.csv"};
    std::string output_path{};

    int trials{3};
    int pq_trials{5};
    int random_trials{3};

    std::uint32_t seed{20260619U};

    std::vector<Vertex> node_values{500U, 1000U, 1500U, 2000U, 2500U, 3000U};
    double node_density_ratio{0.25};

    Vertex density_n{1500U};
    std::vector<double> density_values{1.0, 0.75, 0.50, 0.35, 0.25, 0.15, 0.10, 0.075, 0.05, 0.03};

    Vertex pq_n{1500U};
    double pq_density_ratio{0.10};

    Vertex random_n{1500U};
    double random_density_ratio{0.25};
    std::vector<std::uint32_t> random_graph_seeds{11U, 22U, 33U, 44U, 55U};
};

inline bool should_run(const ProgramOptions& options, char id) {
    if (options.experiments == "all") {
        return true;
    }
    return options.experiments.find(id) != std::string::npos;
}

/*
 * Experiment 1: changing the number of nodes.
 *
 * This reproduces Python Experiment 1. The density ratio is fixed and the
 * number of vertices changes. Only FastHeapDict and the duplicate-entry
 * std::priority_queue baseline are included, matching the two-method Python
 * experiment before the multi-priority-queue comparisons.
 */

inline void run_experiment_1(const ProgramOptions& options, CsvWriter& csv) {
    std::cout << "\n========== Experiment 1: Changing number of nodes ==========\n";
    std::cout << "Fixed density ratio: " << options.node_density_ratio << "\n";

    const auto methods = two_method_experiment_methods();

    for (Vertex n : options.node_values) {
        GeneratedGraph generated = construct_density_graph(n, options.node_density_ratio, options.seed);

        run_methods_on_graph(
            "Experiment 1: changing number of nodes",
            "n=" + std::to_string(n) + ", density=" + std::to_string(options.node_density_ratio),
            generated,
            methods,
            options.trials,
            csv);
    }
}

/*
 * Experiment 2: changing graph density.
 *
 * This reproduces Python Experiment 2. The number of vertices is fixed and
 * the density ratio changes. The purpose is to measure where the indexed heap
 * is still faster than the duplicate-entry baseline as the graph becomes less
 * dense.
 */

inline void run_experiment_2(const ProgramOptions& options, CsvWriter& csv) {
    std::cout << "\n========== Experiment 2: Changing density ratio ==========\n";
    std::cout << "Fixed n: " << options.density_n << "\n";

    const auto methods = two_method_experiment_methods();

    for (double density : options.density_values) {
        GeneratedGraph generated = construct_density_graph(options.density_n, density, options.seed);

        run_methods_on_graph(
            "Experiment 2: changing density ratio",
            "n=" + std::to_string(options.density_n) + ", density=" + std::to_string(density),
            generated,
            methods,
            options.trials,
            csv);
    }
}

/*
 * Experiment 3: C++ priority-queue comparison.
 *
 * This is the C++ counterpart of the Python priority-queue comparison.
 * Python compared FastHeapDict, pqdict, heapdict, and heapq duplicates.
 * C++ compares FastHeapDict with standard-library alternatives:
 * std::priority_queue duplicates, std::set erase+insert decrease-key, and
 * std::multiset duplicates.
 */

inline void run_experiment_3(const ProgramOptions& options, CsvWriter& csv) {
    std::cout << "\n========== Experiment 3: C++ priority queue comparison ==========\n";

    const auto methods = all_cpp_methods();

    std::cout << "Methods included:\n";
    for (const auto& method : methods) {
        std::cout << "  - " << method.name << "\n";
    }

    GeneratedGraph generated = construct_density_graph(options.pq_n, options.pq_density_ratio, options.seed);

    run_methods_on_graph(
        "Experiment 3: C++ priority queue comparison",
        "n=" + std::to_string(options.pq_n) + ", density=" + std::to_string(options.pq_density_ratio),
        generated,
        methods,
        options.pq_trials,
        csv);
}

/*
 * Experiment 4: randomized dense stress graphs.
 *
 * This reproduces Python Experiment 4. The graph size and density are fixed,
 * but multiple graph seeds are used. This checks whether the speedup is stable
 * across several randomized versions of the same dense stress-graph idea.
 */

inline void run_experiment_4(const ProgramOptions& options, CsvWriter& csv) {
    std::cout << "\n========== Experiment 4: Randomized dense stress graphs ==========\n";
    std::cout << "Fixed n: " << options.random_n << "\n";
    std::cout << "Fixed density ratio: " << options.random_density_ratio << "\n";

    const auto methods = all_cpp_methods();

    std::cout << "Methods included:\n";
    for (const auto& method : methods) {
        std::cout << "  - " << method.name << "\n";
    }

    for (std::uint32_t graph_seed : options.random_graph_seeds) {
        GeneratedGraph generated =
            construct_randomized_stress_graph(
                options.random_n,
                options.random_density_ratio,
                graph_seed,
                options.seed);

        run_methods_on_graph(
            "Experiment 4: randomized dense stress graphs",
            "seed=" + std::to_string(graph_seed) +
                ", n=" + std::to_string(options.random_n) +
                ", density=" + std::to_string(options.random_density_ratio),
            generated,
            methods,
            options.random_trials,
            csv);
    }
}

/*
 * Run the selected experiment set and write per-trial rows to the CSV file.
 * All readable output goes through std::cout. main.cpp installs a tee
 * stream so this same text is shown on the terminal and saved to the TXT file.
 */

inline void run_all_experiments(const ProgramOptions& options) {
    CsvWriter csv(options.csv_path);

    std::cout << "Selected experiments: " << options.experiments << "\n";
    std::cout << "CSV: " << options.csv_path << "\n";

    if (should_run(options, '1')) {
        run_experiment_1(options, csv);
    }
    if (should_run(options, '2')) {
        run_experiment_2(options, csv);
    }
    if (should_run(options, '3')) {
        run_experiment_3(options, csv);
    }
    if (should_run(options, '4')) {
        run_experiment_4(options, csv);
    }

    std::cout << "\nCSV written to: " << options.csv_path << "\n";
}

} // namespace fastheapdict

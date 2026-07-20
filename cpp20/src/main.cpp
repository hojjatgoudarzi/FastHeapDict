#include <fastheapdict/benchmark.hpp>
#include <fastheapdict/self_tests.hpp>

#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <vector>

namespace {

bool next_value(int& i, int argc, char** argv, std::string& value) {
    if (i + 1 >= argc) {
        return false;
    }
    ++i;
    value = argv[i];
    return true;
}

std::vector<std::string> split_comma_list(const std::string& raw) {
    std::vector<std::string> items;
    std::stringstream input(raw);
    std::string item;

    while (std::getline(input, item, ',')) {
        const auto first = item.find_first_not_of(" \t\n\r");
        const auto last = item.find_last_not_of(" \t\n\r");

        if (first == std::string::npos) {
            continue;
        }

        items.push_back(item.substr(first, last - first + 1U));
    }

    return items;
}

std::vector<fastheapdict::Vertex> parse_vertex_list(const std::string& raw,
                                           const std::string& option_name) {
    std::vector<fastheapdict::Vertex> values;

    for (const std::string& item : split_comma_list(raw)) {
        const unsigned long value = std::stoul(item);
        if (value > static_cast<unsigned long>(std::numeric_limits<fastheapdict::Vertex>::max())) {
            throw std::runtime_error(option_name + " contains a value that is too large");
        }
        values.push_back(static_cast<fastheapdict::Vertex>(value));
    }

    if (values.empty()) {
        throw std::runtime_error(option_name + " must contain at least one value");
    }

    return values;
}

std::vector<double> parse_double_list(const std::string& raw,
                                      const std::string& option_name) {
    std::vector<double> values;

    for (const std::string& item : split_comma_list(raw)) {
        values.push_back(std::stod(item));
    }

    if (values.empty()) {
        throw std::runtime_error(option_name + " must contain at least one value");
    }

    return values;
}

std::vector<std::uint32_t> parse_u32_list(const std::string& raw,
                                          const std::string& option_name) {
    std::vector<std::uint32_t> values;

    for (const std::string& item : split_comma_list(raw)) {
        const unsigned long value = std::stoul(item);
        if (value > static_cast<unsigned long>(std::numeric_limits<std::uint32_t>::max())) {
            throw std::runtime_error(option_name + " contains a value that is too large");
        }
        values.push_back(static_cast<std::uint32_t>(value));
    }

    if (values.empty()) {
        throw std::runtime_error(option_name + " must contain at least one value");
    }

    return values;
}

void validate_density(double value, const std::string& option_name) {
    if (!(value > 0.0 && value <= 1.0)) {
        throw std::runtime_error(option_name + " must be in (0, 1]");
    }
}

void validate_positive_int(int value, const std::string& option_name) {
    if (value < 1) {
        throw std::runtime_error(option_name + " must be at least 1");
    }
}

void validate_min_vertices(fastheapdict::Vertex value, const std::string& option_name) {
    if (value < 8U) {
        throw std::runtime_error(option_name + " must be at least 8");
    }
}

void validate_options(const fastheapdict::ProgramOptions& options) {
    validate_positive_int(options.trials, "--trials");
    validate_positive_int(options.pq_trials, "--pq-trials");
    validate_positive_int(options.random_trials, "--random-trials");

    for (fastheapdict::Vertex n : options.node_values) {
        validate_min_vertices(n, "--node-values");
    }
    validate_min_vertices(options.density_n, "--density-n");
    validate_min_vertices(options.pq_n, "--pq-n");
    validate_min_vertices(options.random_n, "--random-n");

    validate_density(options.node_density_ratio, "--node-density-ratio");
    validate_density(options.pq_density_ratio, "--pq-density-ratio");
    validate_density(options.random_density_ratio, "--random-density-ratio");

    for (double d : options.density_values) {
        validate_density(d, "--density-values");
    }
}

/*
 * Simple tee stream buffer.
 *
 * After this buffer is installed on std::cout, every character printed to
 * std::cout is written both to the terminal and to the benchmark TXT file.
 * This gives the C++ run the same reproducibility artifact as the Python run
 * created with shell redirection and tee.
 */

class TeeBuffer final : public std::streambuf {
public:
    TeeBuffer(std::streambuf* first, std::streambuf* second)
        : first_(first), second_(second) {}

protected:
    int overflow(int ch) override {
        if (ch == EOF) {
            return !EOF;
        }

        const int a = first_->sputc(static_cast<char>(ch));
        const int b = second_->sputc(static_cast<char>(ch));

        return (a == EOF || b == EOF) ? EOF : ch;
    }

    int sync() override {
        const int a = first_->pubsync();
        const int b = second_->pubsync();
        return (a == 0 && b == 0) ? 0 : -1;
    }

private:
    std::streambuf* first_;
    std::streambuf* second_;
};

std::string default_output_path_from_csv(const std::string& csv_path) {
    const std::filesystem::path csv(csv_path);
    const std::filesystem::path directory = csv.has_parent_path()
        ? csv.parent_path()
        : std::filesystem::path{"."};
    return (directory / "benchmark_output_cpp20.txt").string();
}

void create_parent_directory_if_needed(const std::string& path_string) {
    const std::filesystem::path path(path_string);
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
}

void print_help(const char* program) {
    std::cout
        << "Usage: " << program << " [options]\n\n"
        << "General options:\n"
        << "  -h, --help                     Show this help message\n"
        << "  --self-test                    Run randomized correctness tests\n"
        << "  --experiments all|1,2,3,4     Select benchmark experiments\n"
        << "  --seed N                       Base random seed\n"
        << "  --csv PATH                     CSV output path\n"
        << "  --output PATH                  Text output path\n\n"
        << "Trial counts:\n"
        << "  --trials N                     Trials for Experiments 1 and 2\n"
        << "  --pq-trials N                  Trials for Experiment 3\n"
        << "  --random-trials N              Trials for Experiment 4\n\n"
        << "Experiment 1 (vertex scaling):\n"
        << "  --node-values LIST             Comma-separated vertex counts\n"
        << "  --node-density-ratio R         Fixed density ratio\n\n"
        << "Experiment 2 (density scaling):\n"
        << "  --density-n N                  Fixed vertex count\n"
        << "  --density-values LIST          Comma-separated density ratios\n"
        << "  --works-threshold X            Speedup threshold used in the summary\n\n"
        << "Experiment 3 (priority queues):\n"
        << "  --pq-n N                       Fixed vertex count\n"
        << "  --pq-density-ratio R           Density ratio; overrides automatic selection\n"
        << "  --default-pq-density-ratio R   Fallback density ratio\n\n"
        << "Experiment 4 (random graphs):\n"
        << "  --random-n N                   Fixed vertex count\n"
        << "  --random-density-ratio R       Fixed density ratio\n"
        << "  --random-graph-seeds LIST      Comma-separated random seeds\n";
}
} // namespace

int main(int argc, char** argv) {
    fastheapdict::ProgramOptions options;

    try {
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];

            if (arg == "--help" || arg == "-h") {
                print_help(argv[0]);
                return 0;
            } else if (arg == "--self-test") {
                options.self_test = true;
            } else if (arg == "--csv") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--csv requires a value");
                }
                options.csv_path = value;
            } else if (arg == "--output") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--output requires a value");
                }
                options.output_path = value;
            } else if (arg == "--experiments") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--experiments requires a value");
                }
                options.experiments = value;
            } else if (arg == "--trials") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--trials requires a value");
                }
                options.trials = std::stoi(value);
            } else if (arg == "--pq-trials") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--pq-trials requires a value");
                }
                options.pq_trials = std::stoi(value);
            } else if (arg == "--random-trials") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--random-trials requires a value");
                }
                options.random_trials = std::stoi(value);
            } else if (arg == "--seed") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--seed requires a value");
                }
                options.seed = static_cast<std::uint32_t>(std::stoul(value));
            } else if (arg == "--node-values") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--node-values requires a value");
                }
                options.node_values = parse_vertex_list(value, "--node-values");
            } else if (arg == "--node-density-ratio") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--node-density-ratio requires a value");
                }
                options.node_density_ratio = std::stod(value);
            } else if (arg == "--density-n") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--density-n requires a value");
                }
                options.density_n = static_cast<fastheapdict::Vertex>(std::stoul(value));
            } else if (arg == "--density-values") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--density-values requires a value");
                }
                options.density_values = parse_double_list(value, "--density-values");
            } else if (arg == "--pq-n") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--pq-n requires a value");
                }
                options.pq_n = static_cast<fastheapdict::Vertex>(std::stoul(value));
            } else if (arg == "--pq-density-ratio") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--pq-density-ratio requires a value");
                }
                options.pq_density_ratio = std::stod(value);
            } else if (arg == "--random-n") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--random-n requires a value");
                }
                options.random_n = static_cast<fastheapdict::Vertex>(std::stoul(value));
            } else if (arg == "--random-density-ratio") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--random-density-ratio requires a value");
                }
                options.random_density_ratio = std::stod(value);
            } else if (arg == "--random-graph-seeds") {
                std::string value;
                if (!next_value(i, argc, argv, value)) {
                    throw std::runtime_error("--random-graph-seeds requires a value");
                }
                options.random_graph_seeds = parse_u32_list(value, "--random-graph-seeds");
            } else {
                throw std::runtime_error("unknown argument: " + arg);
            }
        }

        validate_options(options);

        if (options.output_path.empty()) {
            options.output_path = default_output_path_from_csv(options.csv_path);
        }

        create_parent_directory_if_needed(options.csv_path);
        create_parent_directory_if_needed(options.output_path);

        std::ofstream output_file(options.output_path);
        if (!output_file) {
            throw std::runtime_error("could not open output TXT file: " + options.output_path);
        }

        TeeBuffer tee(std::cout.rdbuf(), output_file.rdbuf());
        std::streambuf* old_cout = std::cout.rdbuf(&tee);

        std::cout << "FastHeapDict C++20 benchmark\n";
        std::cout << "CSV output: " << options.csv_path << "\n";
        std::cout << "TXT output: " << options.output_path << "\n";
        std::cout << "Timing rule: adjacency list is built first; timer starts immediately after that, matching the Python implementation.\n";

        if (options.self_test) {
            fastheapdict::run_self_tests();
        }

        fastheapdict::run_all_experiments(options);

        std::cout.rdbuf(old_cout);
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }

    return 0;
}

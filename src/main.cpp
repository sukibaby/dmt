#include "country.hpp"
#include "mirror_fetcher.hpp"
#include "performance_tester.hpp"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {
bool compareByLatency(const PerformanceResult &A, const PerformanceResult &B) {
    return A.TransferDelayMs < B.TransferDelayMs;
}

bool compareBySpeed(const PerformanceResult &A, const PerformanceResult &B) {
    return A.DownloadSpeedMbps > B.DownloadSpeedMbps;
}

int myStoi(const char *flag, const char *inputStr) {
    long long ret; // if some architecture really has weird int sizes, then let
                   // it rock baby
    auto [endpointer, errorcode] =
        std::from_chars(inputStr, inputStr + std::strlen(inputStr), ret);

    // Assuming the user intentionally meant "as large as possible", just clamp
    // to max int. (this is presumably to disable timeouts or show all results
    // in the final ranking) We need to check out_of_range first for consistency
    // between compilers
    if (errorcode == std::errc::result_out_of_range)
        return std::numeric_limits<int>::max();

    if (errorcode == std::errc::invalid_argument || ret == 0) {
        std::cerr << "Error: " << flag << " value is out of range.\n";
        std::exit(EXIT_FAILURE);
    }

    if (ret < 0) {
        std::cerr << "Error: " << flag << " value cannot be negative.\n";
        std::exit(EXIT_FAILURE);
    }

    if (ret > (long long)std::numeric_limits<int>::max())
        return std::numeric_limits<int>::max();

    return static_cast<int>(ret);
}

std::string howdy() {
    std::ostringstream Out;
    Out << R"(  --country <codes>             Filter mirrors by country. Uses ISO 3166-1 alpha-2 country codes (such as FR, DE, US, CN, etc.). Separate multiple codes with commas.
  --no-official-mirrors         Exclude debian.org mirrors
  --only-official-mirrors       Only test debian.org mirrors
  --count <number>              Number of top results to display. Default is 5.
  --timeout <milliseconds>      How long to wait before giving up on each mirror. Default is )";
    Out << (static_cast<double>(PerformanceTester::DefaultTimeoutMs) / 1000.0)
        << " seconds (" << PerformanceTester::DefaultTimeoutMs << " ms).\n";
    Out << R"(  --help                        This help message! For further details, please see the man page (man dmt).
)";
    return Out.str();
}
} // namespace

inline void
printTestingDuration(std::ostream &Out,
                     std::chrono::steady_clock::time_point StartTime,
                     std::chrono::steady_clock::time_point EndTime) {
    const auto Duration =
        std::chrono::duration_cast<std::chrono::seconds>(EndTime - StartTime);
    Out << "Testing complete. Took " << Duration.count() << " seconds.\n\n";
}

inline void printInitialResults(std::ostream &Out, size_t TotalTested,
                                int Reachable) {
    const float PercentReachable =
        (TotalTested > 0) ? (static_cast<float>(Reachable) /
                             static_cast<float>(TotalTested) * 100.0f)
                          : 0.0f;

    Out << std::string(100, '=') << "\n\n";
    Out << "Summary:\n";
    Out << "  Total mirrors tested: " << TotalTested << "\n";
    Out << "  Reachable mirrors: " << Reachable << " (" << PercentReachable
        << "%)\n";
    Out << "  Unreachable mirrors: "
        << (TotalTested - static_cast<size_t>(Reachable)) << " ("
        << (100.0f - PercentReachable) << "%)\n";
}

template <typename T, typename Comparator, typename MetricT>
inline void
printTopResults(std::ostream &Out, const std::vector<T> &Source, int TopCount,
                Comparator Comp, std::string_view HeadingText,
                MetricT T::*MetricMember, std::string_view MetricUnit) {
    std::vector<T> Temp = Source;
    std::sort(Temp.begin(), Temp.end(), Comp);

    Out << "\n  Top " << static_cast<size_t>(TopCount) << " " << HeadingText
        << ":\n";
    for (size_t Idx = 0;
         Idx < static_cast<size_t>(TopCount) && Idx < Temp.size(); ++Idx) {
        const auto &Item = Temp[Idx];
        Out << "    " << (Idx + 1) << ". " << dm_url(Item.Mirror) << " - "
            << std::fixed << std::setprecision(2) << (Item.*MetricMember)
            << MetricUnit << "\n";
    }
}

// Filter Debian mirrors by country and official status.
// Returns a vector of mirrors matching the given filters.
std::vector<DebianMirror>
filterMirrors(const std::vector<DebianMirror> &Mirrors, bool ExcludeOfficial,
              bool OnlyOfficial, const std::vector<std::string> &CountryNames) {
    std::vector<DebianMirror> Filtered;
    Filtered.reserve(Mirrors.size());

    for (const auto &Mirror : Mirrors) {
        bool IsOfficial =
            dm_url(Mirror).find("debian.org") != std::string::npos;
        bool MatchesLocation =
            CountryNames.empty() ||
            std::find(CountryNames.begin(), CountryNames.end(),
                      dm_country(Mirror)) != CountryNames.end();

        if (!MatchesLocation)
            continue;

        if (OnlyOfficial && IsOfficial)
            Filtered.push_back(Mirror);
        else if (ExcludeOfficial && !IsOfficial)
            Filtered.push_back(Mirror);
        else if (!ExcludeOfficial && !OnlyOfficial)
            Filtered.push_back(Mirror);
    }

    return Filtered;
}

// Main entry point: parse args, fetch mirrors, run tests.
// Returns 0 on success, non-zero on failure.
int main(int argc, char *argv[]) {
    // Setup default arguments
    std::string Location;
    std::vector<std::string> CountryNames;
    bool CountrySpecified = false;
    bool ExcludeOfficial = false;
    bool OnlyOfficial = false;
    int TopCount = 5; // default number of "Top" results to display

    // Check argument size before parsing
    constexpr int MaxArgs = 4096;
    if (argc < 0)
        return 1; // defensive
    if (argc > MaxArgs) {
        std::cerr << "Error: too many arguments\n";
        return 1;
    }

    // Parse command-line arguments
    for (int i = 1; i < argc; ++i) {
        std::string Arg = argv[i];
        if (Arg == "--country" && i + 1 < argc) {
            CountrySpecified = true;
            Location = argv[++i];
        } else if (Arg == "--no-official-mirrors") {
            ExcludeOfficial = true;
        } else if (Arg == "--only-official-mirrors") {
            OnlyOfficial = true;
        } else if (Arg == "--count" && i + 1 < argc) {
            // We'll clamp this later after fetching mirrors. So for now, just
            // parse/validate.
            const char *countValueString = argv[++i];
            TopCount = myStoi("--count", countValueString);
        } else if (Arg == "--help") {
            std::cout << howdy();
            return 0;
        } else if (Arg == "--timeout" && i + 1 < argc) {
            const char *timeoutValueString = argv[++i];
            const int TimeoutArgs = myStoi("--timeout", timeoutValueString);
            PerformanceTester::RequestTimeoutMs.store(
                static_cast<long>(TimeoutArgs));

            if (TimeoutArgs < 1000) {
                std::cerr << "\nWARNING: a timeout of less than 1 second is "
                             "not recommended.\n"
                          << "As a reminder, --timeout takes a time value "
                             "measured in milliseconds.\n"
                          << "Did you definitely mean to run the program with "
                             "such a short timeout? (y/n): ";
                char Response;
                std::cin >> Response;
                if (Response != 'y' && Response != 'Y') {
                    std::exit(EXIT_FAILURE);
                }
                std::cerr << "\n";
            } else if (TimeoutArgs < 3000) {
                std::cout << "Note: A timeout of less than 3 seconds may lead "
                             "to many mirrors being marked as unreachable.\n";
            } else if (TimeoutArgs == std::numeric_limits<int>::max()) {
                // fun fact - INT_MAX is 2147483647, which is about 3.5 weeks. i
                // wonder if curl will try to wait that long...
                std::cout << "Request timeouts are disabled.\n";
            } else {
                const float TimeoutSeconds =
                    static_cast<float>(TimeoutArgs) / 1000.0f;
                std::cout << "Using request timeout of " << TimeoutSeconds
                          << " seconds (" << TimeoutArgs << " ms)\n";
            }
        } else {
            std::cerr << "Error: Unknown option '" << Arg << "'\n";
            return 1;
        }
    }

    // Validate that --country was given one or more valid codes
    if (CountrySpecified && Location.empty()) {
        std::cerr << "Error: --country requires a valid ISO 3166-1 alpha-2 "
                     "country code\n";
        return 1;
    }

    if (!Location.empty()) {
        std::string_view Remaining(Location);
        while (true) {
            const size_t Comma = Remaining.find(',');
            const std::string_view RawCode = Remaining.substr(0, Comma);
            const std::string Code =
                RawCode.size() == 2 ? dmt::normalizeCountryCode(RawCode) : "";
            const std::string CountryName = dmt::countryCodeToName(Code);

            if (CountryName.empty()) {
                std::cerr << "Error: Invalid country code '" << RawCode
                          << "'\n";
                return 1;
            }

            CountryNames.push_back(CountryName);
            if (Comma == std::string_view::npos)
                break;
            Remaining.remove_prefix(Comma + 1);
        }
    }

    // If only-official-mirrors is specified, use predefined official mirrors to
    // avoid a web fetch
    std::vector<DebianMirror> Mirrors;
    if (OnlyOfficial) {
        if (!Location.empty()) {
            std::cout << "Using official mirrors for ";
            for (size_t i = 0; i < CountryNames.size(); ++i) {
                if (i > 0)
                    std::cout << ", ";
                std::cout << CountryNames[i];
            }
            std::cout << "...\n";
            Mirrors = filterMirrors(MirrorFetcher::getOfficialMirrors(), false,
                                    true, CountryNames);
        } else {
            std::cout << "Using all official Debian mirrors...\n";
            Mirrors = MirrorFetcher::getOfficialMirrors();
        }
    } else {
        std::cout << "Fetching mirror list...\n";
        Mirrors = MirrorFetcher::fetchMirrors();
    }

    if (Mirrors.empty()) {
        std::cerr << "Error: Failed to fetch mirrors\n";
        return 1;
    }

    // Announce how many mirrors we parsed from the Debian mirror list
    std::cout << "Found " << Mirrors.size() << " mirrors.\n";

    // Apply filtering only if we fetched from the web (not using predefined
    // official mirrors)
    if (!OnlyOfficial) {
        Mirrors =
            filterMirrors(Mirrors, ExcludeOfficial, OnlyOfficial, CountryNames);
        if (CountrySpecified || ExcludeOfficial)
            std::cout << "After filtering: " << Mirrors.size() << " mirrors.\n";
    }

    // Now that we know how many mirrors we have, ensure TopCount is not some
    // larger value
    if (static_cast<size_t>(TopCount) > Mirrors.size()) {
        std::cout << "We were hoping to display results for the top "
                  << TopCount << " mirrors, but "
                  << "I could only find " << Mirrors.size()
                  << " valid mirrors, so I'll be sure everything is "
                  << "displayed in the final results.\n";
        TopCount = static_cast<int>(Mirrors.size());
    }

    const auto StartTime = std::chrono::steady_clock::now();
    auto Results = PerformanceTester::testAllMirrors(Mirrors);
    const auto EndTime = std::chrono::steady_clock::now();
    printTestingDuration(std::cout, StartTime, EndTime);

    int Reachable = 0;
    double AverageNetworkDelay = 0.0;
    double AverageSpeed = 0.0;

    for (const auto &Result : Results) {
        if (Result.IsReachable) {
            Reachable++;
            AverageNetworkDelay += Result.TransferDelayMs;
            AverageSpeed += Result.DownloadSpeedMbps;
        }
    }

    printInitialResults(std::cout, Results.size(), Reachable);

    if (Reachable > 0) {
        const float AvgDelayInSeconds =
            (static_cast<float>(AverageNetworkDelay) /
             static_cast<float>(Reachable)) /
            1000.0f;
        std::cout << "\n  Average time to start transfer: " << std::fixed
                  << std::setprecision(2) << AvgDelayInSeconds << " seconds\n";
        std::cout << "  Average speed: " << std::fixed << std::setprecision(2)
                  << (AverageSpeed / Reachable) << " Mbps\n";

        std::vector<PerformanceResult> ReachableResults;
        for (const auto &Result : Results) {
            if (Result.IsReachable)
                ReachableResults.push_back(Result);
        }

        // Top results by latency (fastest first, slowest last)
        printTopResults(std::cout, ReachableResults, TopCount, compareByLatency,
                        "ranked by time to start transfer",
                        &PerformanceResult::TransferDelayMs, " ms");

        // Top results by speed (fastest first, slowest last)
        printTopResults(std::cout, ReachableResults, TopCount, compareBySpeed,
                        "ranked by overall download speed",
                        &PerformanceResult::DownloadSpeedMbps, " Mbps");
    }

    std::cout << "\n";

    return 0;
}

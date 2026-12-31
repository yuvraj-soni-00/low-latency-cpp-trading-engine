#include <charconv>
#include "market_event.hpp"
#include <array>
#include <string_view>
#include <vector>
#include <filesystem>

namespace trading::simulator{
    class CsvParser{
        std::array<std::string_view, 7> split_csv(std::string_view line);

        template<typename T>
        T parse_integer(std::string_view num);

        public:
        MarketEvent parse_event(std::string_view line);
        std::vector<MarketEvent> load_csv(const std::filesystem::path& path);
    };
}
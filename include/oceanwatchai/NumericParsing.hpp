#pragma once

#include <charconv>
#include <cmath>
#include <concepts>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace oceanwatchai::detail {

template <typename Number>
concept HasFloatingFromChars = requires(const char* first, const char* last, Number& value) {
    { std::from_chars(first, last, value) } -> std::same_as<std::from_chars_result>;
};

template <typename Number>
[[nodiscard]] bool parse_finite_number(std::string_view text, Number& result)
{
    if (text.empty() || text.front() == '+') {
        return false;
    }

    if constexpr (HasFloatingFromChars<Number>) {
        const char* first = text.data();
        const char* last = first + text.size();
        const auto [next, error] = std::from_chars(first, last, result);
        return error == std::errc{} && next == last && std::isfinite(result);
    } else {
        std::istringstream input{std::string{text}};
        input.imbue(std::locale::classic());
        input >> std::noskipws >> result;
        return !input.fail() &&
            input.rdbuf()->sgetc() == std::char_traits<char>::eof() &&
            std::isfinite(result);
    }
}

} // namespace oceanwatchai::detail

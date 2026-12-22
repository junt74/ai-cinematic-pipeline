#include <iostream>
#include <string_view>

int main() {
    constexpr std::string_view status = "C++17 toolchain ready";
    std::cout << status << '\n';
}

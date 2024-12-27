#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <unistd.h>

inline void printMarketSDKRetroLogo() {
    std::ostringstream oss;

    const std::vector<std::string> colors = {
        "\033[31m", "\033[33m", "\033[32m",
        "\033[36m", "\033[34m", "\033[35m"};
    const std::string bold = "\033[1m";
    const std::string reset = "\033[0m";
    const std::string dim = "\033[2m";
    const std::string italic = "\033[3m";

    oss << '\n';

    // 彩色 ASCII 标志
    const std::vector<std::string> art = {
        "███╗   ███╗ █████╗ ██████╗ ██╗  ██╗███████╗████████╗   ██████╗ ██████╗ ██╗  ██╗",
        "████╗ ████║██╔══██╗██╔══██╗██║ ██╔╝██╔════╝╚══██╔══╝  ██╔════╝██╔══██╗██║ ██╔╝",
        "██╔████╔██║███████║██████╔╝█████╔╝ █████╗     ██║     ███████╗██║  ██║█████═╝ ",
        "██║╚██╔╝██║██╔══██║██╔══██╗██╔═██╗ ██╔══╝     ██║     ╚════██║██║  ██║██╔═██╗ ",
        "██║ ╚═╝ ██║██║  ██║██║  ██║██║  ██╗███████╗   ██║     ██████╔╝██████╔╝██║  ██╗",
        "╚═╝     ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝   ╚═╝     ╚═════╝ ╚═════╝ ╚═╝  ╚═╝"
    };

    for (size_t i = 0; i < art.size(); ++i) {
        const std::string& color = colors[i % colors.size()];
        oss << bold << color << art[i] << reset << '\n';
    }

    // 分隔线
    oss << '\n' << dim
        << "========================================================================================"
        << reset << '\n';

    oss << colors[5] << bold
        << "              ⚡ Ultra-Low Latency  •  Zero Packet Loss  •  Peak Performance ⚡"
        << reset << '\n';

    oss << dim
        << "========================================================================================"
        << reset << "\n";

    oss << colors[2]
        << "      📈  MarketSDK Engine: Accelerate · Stream · Soar"
        << colors[5] << "   |   © 2025 MarketSDK"
        << reset << "\n";


    // 一次性写出（防止输出打断或并发交叉）
    std::string out = oss.str();
    ::write(STDOUT_FILENO, out.data(), out.size());
}

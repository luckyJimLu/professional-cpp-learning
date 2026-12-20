#include <filesystem>
#include <fstream>
#include <iostream>
#include <system_error>

namespace fs = std::filesystem;

int main() {
    std::error_code ec;
    const fs::path base = fs::temp_directory_path(ec) / "pcpp_day113_demo";
    fs::create_directories(base, ec);

    const fs::path log_file = base / "status.log";
    {
        std::ofstream out{log_file, std::ios::binary};
        out << "ok\n";
    }

    int regular_files = 0;
    for (const auto& entry : fs::directory_iterator{base, ec}) {
        if (entry.is_regular_file(ec)) {
            ++regular_files;
            std::cout << "file=" << entry.path().filename().string()
                      << " size=" << entry.file_size(ec) << '\n';
        }
    }

    fs::remove_all(base, ec);
    std::cout << "count=" << regular_files << " ec=" << ec.value() << '\n';
}

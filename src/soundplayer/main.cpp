#include <args.hpp>
#include <echo.hpp>

#include <miniaudio.h>
#include <print>

namespace { } // namespace

int main(int argc, char* argv[])
{
    args::name("soundplayer");
    args::help("-h", "--help");
    auto inputFilePath = args::string("-i", "--input")
                             .required()
                             .metavar("FILE")
                             .help("path to the input file");
    args::parse(argc, argv);

    std::println("input file path: {}", *inputFilePath);

    //echo::init();

    //auto decoder = ma_decoder{};
    //auto result = ma_decoder_init_file();
}

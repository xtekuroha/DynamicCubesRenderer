#include "dcr/app/application.hpp"
#include "dcr/app/cli.hpp"

#include <exception>
#include <iostream>
#include <string_view>
#include <vector>

int main(int argc, char** argv) {
    try {
        std::vector<std::string_view> arguments;
        if (argc > 1) {
            arguments.reserve(static_cast<std::size_t>(argc - 1));
            for (int index = 1; index < argc; ++index) {
                arguments.emplace_back(argv[index]);
            }
        }

        const dcr::CliParseResult parsed = dcr::parseCommandLine(arguments);
        if (parsed.showHelp) {
            std::cout << dcr::helpText();
            return 0;
        }
        if (parsed.showVersion) {
            std::cout << dcr::versionText() << '\n';
            return 0;
        }
        if (!parsed.error.empty() || !parsed.options.has_value()) {
            std::cerr << "DynamicCubesRenderer: " << parsed.error << '\n'
                      << "Try 'dynamic-cubes-renderer --help' for usage.\n";
            return 2;
        }
        return dcr::runApplication(*parsed.options);
    } catch (const std::exception& exception) {
        std::cerr << "DynamicCubesRenderer: " << exception.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "DynamicCubesRenderer: unknown fatal error\n";
        return 1;
    }
}

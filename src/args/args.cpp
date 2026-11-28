#include <args.hpp>

#include <cstdlib>
#include <format>
#include <iostream>
#include <ranges>
#include <sstream>

namespace args {

void Flag::help(std::string_view help)
{
    _data->help = help;
}

bool Flag::operator*()
{
    return _data->isSet;
}

Option Option::required()
{
    _data->required = true;
    return *this;
}

Option Option::metavar(std::string_view metavar)
{
    _data->metavar = metavar;
    return *this;
}

Option Option::help(std::string_view help)
{
    _data->help = help;
    return *this;
}

std::string_view Option::operator*()
{
    return _data->value;
}

void Parser::addKey(Key key, size_t index)
{
    bool success = false;
    if (key.isLong) {
        auto [it, inserted] = _longIndex.insert({key.name, index});
        success = inserted;
    } else {
        auto [it, inserted] = _shortIndex.insert({key.name.at(0), index});
        success = inserted;
    }

    if (!success) {
        throw std::runtime_error(
            std::format("duplicate key: {}", key.fullName()));
    }
}

Flag Parser::addFlag(const std::vector<Key>& keys)
{
    auto data = std::make_shared<Data>();
    for (const auto& key : keys) {
        data->flags.emplace_back(key.fullName());
    }
    _datas.push_back(data);

    for (const auto& key : keys) {
        addKey(key, _datas.size() - 1);
    }

    return Flag{data};
}

Flag Parser::addHelp(const std::vector<Key>& keys)
{
    auto data = std::make_shared<Data>();
    for (const auto& key : keys) {
        data->flags.emplace_back(key.fullName());
    }
    data->isHelp = true;
    data->help = "print help";
    _datas.push_back(data);

    for (const auto& key : keys) {
        addKey(key, _datas.size() - 1);
    }

    return Flag{data};
}

Option Parser::addOption(const std::vector<Key>& keys)
{
    auto data = std::make_shared<Data>();
    for (const auto& key : keys) {
        data->flags.emplace_back(key.fullName());
        data->expectsValue = true;
    }
    _datas.push_back(data);

    for (const auto& key : keys) {
        addKey(key, _datas.size() - 1);
    }

    return Option{data};
}

const std::vector<std::string>& Parser::args() const
{
    return _positionals;
}

void Parser::parse(int argc, char* argv[])
{
    _positionals.clear();

    bool parsing = true;
    bool printHelp = false;
    std::shared_ptr<Data> expectingValue = nullptr;
    std::string expectingKey;
    for (int i = 1; i < argc && !printHelp; i++) {
        auto arg = std::string_view{argv[i]};

        if (!parsing) {
            _positionals.emplace_back(arg);
            continue;
        }

        if (expectingValue != nullptr) {
            expectingValue->value = arg;
            expectingValue = nullptr;
            continue;
        }

        if (arg == "--") {
            parsing = false;
            continue;
        }

        if (arg.starts_with("--") && arg != "--") {
            auto eq = arg.find('=');
            if (eq == std::string_view::npos) {
                eq = arg.length();
            }

            auto name = arg.substr(2, eq - 2);
            if (name.empty()) {
                throw std::runtime_error(
                    std::format("invalid option: {}", arg));
            }

            auto it = _longIndex.find(std::string{name});
            if (it == _longIndex.end()) {
                throw std::runtime_error(
                    std::format("unknown option '{}' in {}", name, arg));
            }
            auto data = _datas.at(it->second);

            data->isSet = true;
            if (data->isHelp) {
                printHelp = true;
            }
            if (!data->expectsValue && eq < arg.length()) {
                throw std::runtime_error(
                    std::format("option does not expect a value: {}", arg));
            }

            if (data->expectsValue) {
                if (eq < arg.length()) {
                    data->value = arg.substr(eq + 1);
                } else {
                    expectingValue = data;
                    expectingKey = arg;
                }
            }

            continue;
        }

        if (arg.starts_with('-') && arg.length() >= 2) {
            for (size_t j = 1; j < arg.length(); j++) {
                auto it = _shortIndex.find(arg.at(j));
                if (it == _shortIndex.end()) {
                    throw std::runtime_error(
                        std::format(
                            "unknown short option '{}' in {}", arg.at(j), arg));
                }

                auto data = _datas.at(it->second);
                data->isSet = true;
                if (data->isHelp) {
                    printHelp = true;
                }

                if (data->expectsValue) {
                    if (j + 1 < arg.length()) {
                        data->value = arg.substr(j + 1);
                    } else {
                        expectingValue = data;
                        expectingKey = arg;
                    }
                    break;
                }
            }

            continue;
        }

        _positionals.emplace_back(arg);
    }

    if (expectingValue != nullptr) {
        throw std::runtime_error(
            std::format("option never got its value: {}", expectingKey));
    }

    if (printHelp) {
        this->printHelp(std::cerr);
        std::exit(2);
    }

    auto missingOptions = std::vector<std::string>{};
    for (const auto& data : _datas) {
        if (data->required && !data->isSet) {
            missingOptions.push_back(data->flags.front());
        }
    }
    if (!missingOptions.empty()) {
        auto msg = std::ostringstream{};
        msg << "missing required options: " << missingOptions.front();
        for (const auto& opt : missingOptions | std::views::drop(1)) {
            msg << ", " << opt;
        }
        throw std::runtime_error{msg.str()};
    }
}

void Parser::printHelp(std::ostream& output)
{
    output << "usage:\n  ";
    if (!_name.empty()) {
        output << _name;
    } else {
        output << "EXE";
    }

    for (const auto& data : _datas) {
        output << " ";
        if (!data->required) {
            output << "[";
        }
        output << data->flags.front();
        if (data->expectsValue) {
            output << " " << data->metavar;
        }
        if (!data->required) {
            output << "]";
        }
    }

    output << "\n\noptions:\n";

    for (const auto& data : _datas) {
        output << "  ";
        if (auto it = data->flags.begin(); it != data->flags.end()) {
            output << *it++;
            for (; it != data->flags.end(); ++it) {
                output << ", " << *it;
            }
        }
        output << "  ";
        if (!data->help.empty()) {
            output << " " << data->help;
        }
        output << "\n";
    }
}

void Parser::name(std::string_view name)
{
    _name = name;
}

Parser& globalParser()
{
    static auto gp = Parser{};
    return gp;
}

const std::vector<std::string>& args()
{
    return globalParser().args();
}

void parse(int argc, char* argv[])
{
    globalParser().parse(argc, argv);
}

void printHelp(std::ostream& output)
{
    globalParser().printHelp(output);
}

void name(std::string_view name)
{
    globalParser().name(name);
}

} // namespace args

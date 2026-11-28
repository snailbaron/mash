#pragma once

#include <concepts>
#include <format>
#include <map>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace args {

struct Key {
    Key(std::string_view s)
    {
        auto err = std::runtime_error(
            std::format(
                "bad key '{}': a valid key must look like -k or --key, "
                "never containing =",
                s));

        if (s.contains('=')) {
            throw std::move(err);
        }

        if (s.starts_with('-') && s.length() == 2 && s != "--") {
            isLong = false;
            name = s.substr(1);
            return;
        }
        if (s.starts_with("--") && s != "--") {
            isLong = true;
            name = s.substr(2);
            return;
        }

        throw std::move(err);
    }

    Key(const char* s)
        : Key(std::string_view{s})
    { }

    std::string fullName() const
    {
        using namespace std::string_literals;

        auto s = "-"s;
        if (isLong) {
            s += '-';
        }
        s += name;
        return s;
    }

    bool isLong = false;
    std::string name;
};

struct Data {
    bool isSet = false;
    bool isHelp = false;
    bool expectsValue = false;
    bool required = false;
    std::string value;
    std::string metavar = "VALUE";
    std::string help;
    std::vector<std::string> flags;
};

class Flag {
public:
    Flag(std::shared_ptr<Data> data)
        : _data(std::move(data))
    { }

    void help(std::string_view help);

    bool operator*();

private:
    std::shared_ptr<Data> _data;
};

class Option {
public:
    Option(std::shared_ptr<Data> data)
        : _data(std::move(data))
    { }

    Option required();
    Option metavar(std::string_view metavar);
    Option help(std::string_view help);

    std::string_view operator*();

private:
    std::shared_ptr<Data> _data;
};

class Parser {
public:
    Flag flag(std::convertible_to<Key> auto&&... keys)
    requires(sizeof...(keys) > 0)
    {
        auto keyVector = std::vector<Key>{};
        (keyVector.push_back(std::forward<decltype(keys)>(keys)), ...);
        return addFlag(keyVector);
    }

    Flag help(std::convertible_to<Key> auto&&... keys)
    requires(sizeof...(keys) > 0)
    {
        auto keyVector = std::vector<Key>{};
        (keyVector.emplace_back(std::forward<decltype(keys)>(keys)), ...);
        return addHelp(keyVector);
    }

    Option string(std::convertible_to<Key> auto&&... keys)
    requires(sizeof...(keys) > 0)
    {
        auto keyVector = std::vector<Key>{};
        (keyVector.emplace_back(std::forward<decltype(keys)>(keys)), ...);
        return addOption(keyVector);
    }

    const std::vector<std::string>& args() const;
    void parse(int argc, char* argv[]);
    void printHelp(std::ostream& output);
    void name(std::string_view name);

private:
    void addKey(Key key, size_t index);

    Flag addFlag(const std::vector<Key>& keys);
    Flag addHelp(const std::vector<Key>& keys);
    Option addOption(const std::vector<Key>& keys);

    std::vector<std::shared_ptr<Data>> _datas;
    std::map<char, size_t> _shortIndex;
    std::map<std::string, size_t> _longIndex;

    std::vector<std::string> _positionals;
    std::string _name;
};

Parser& globalParser();

Flag flag(std::convertible_to<Key> auto&&... keys)
{
    return globalParser().flag(std::forward<decltype(keys)>(keys)...);
}

Flag help(std::convertible_to<Key> auto&&... keys)
{
    return globalParser().help(std::forward<decltype(keys)>(keys)...);
}

Option string(std::convertible_to<Key> auto&&... keys)
{
    return globalParser().string(std::forward<decltype(keys)>(keys)...);
}

const std::vector<std::string>& args();
void parse(int argc, char* argv[]);
void printHelp(std::ostream& output);
void name(std::string_view name);

} // namespace args

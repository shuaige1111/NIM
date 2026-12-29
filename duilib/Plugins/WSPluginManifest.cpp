#include "WSPluginInternal.h"
#include "core/NimVersion.h"
#include <fstream>
#include <charconv>
#include <stdexcept>
#include <array>
#include <cstring>

// 清单只允许一层对象、字符串、布尔、接口版本和控件数组。拒绝重复字段和任意库路径。
class WSManifestReader final
{
  public:
    explicit WSManifestReader(std::string bytes) : data_(std::move(bytes))
    {
        if (data_.compare(0, 3, "\xef\xbb\xbf") == 0)
        {
            at_ = 3;
        }
    }
    static bool Identifier(const std::string& value)
    {
        return !value.empty() && value.size() <= 128 && value.front() != '.' &&
               value.find("..") == std::string::npos &&
               value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") ==
                   std::string::npos;
    }
    void Parse(WSPluginInfo& info)
    {
        std::set<std::string> keys;
        std::string library;
        Expect('{');
        do
        {
            auto key = String();
            if (!keys.insert(key).second)
            {
                Fail();
            }
            Expect(':');
            if (key == "id")
            {
                info.id = String();
            }
            else if (key == "name")
            {
                info.name = String();
            }
            else if (key == "library")
            {
                library = String();
            }
            else if (key == "version")
            {
                info.version = String();
            }
            else if (key == "minimumNimVersion")
            {
                info.minimumNimVersion = String();
            }
            else if (key == "designer")
            {
                Space();
                if (data_.compare(at_, 4, "true") == 0)
                {
                    at_ += 4;
                    info.designer = true;
                }
                else if (data_.compare(at_, 5, "false") == 0)
                {
                    at_ += 5;
                }
                else
                {
                    Fail();
                }
            }
            else if (key == "pluginApi")
            {
                Space();
                auto result = std::from_chars(data_.data() + at_, data_.data() + data_.size(), info.pluginApi);
                if (result.ec != std::errc{})
                {
                    Fail();
                }
                at_ = size_t(result.ptr - data_.data());
            }
            else if (key == "controls")
            {
                Expect('[');
                std::set<std::wstring> unique;
                do
                {
                    auto tag = String();
                    auto name = WSPluginRegistry::Wide(WSPluginRegistry::String(tag));
                    if (!WSRegistry::ValidName(name) || !unique.insert(name).second || unique.size() > 256)
                    {
                        Fail();
                    }
                    info.controls.push_back(name);
                } while (Take(','));
                Expect(']');
            }
            else
            {
                Fail();
            }
        } while (Take(','));
        Expect('}');
        Space();
        if (at_ != data_.size() || !Identifier(info.id) || info.name.empty() || info.controls.empty() ||
            !keys.count("designer") || !keys.count("pluginApi") || !Identifier(info.version))
        {
            Fail();
        }
        if (library.empty())
        {
            // 兼容未指定 library 的清单，仅允许目录中有一个同平台模块。
            for (const auto& file : std::filesystem::directory_iterator(info.manifest.parent_path()))
            {
                if (file.path().extension() == Suffix())
                {
                    if (!library.empty())
                    {
                        Fail();
                    }
                    library = file.path().stem().u8string();
                }
            }
        }
        if (!Identifier(library))
        {
            Fail();
        }
        info.library = info.manifest.parent_path() / (library + Suffix());
    }

  private:
    static const char* Suffix()
    {
#ifdef _WIN32
        return ".dll";
#else
        return ".so";
#endif
    }
    [[noreturn]] static void Fail()
    {
        throw std::runtime_error("Invalid or incomplete plugin.json");
    }
    void Space()
    {
        while (at_ < data_.size() && std::strchr(" \n\r\t", data_[at_]))
        {
            ++at_;
        }
    }
    bool Take(char c)
    {
        Space();
        if (at_ >= data_.size() || data_[at_] != c)
        {
            return false;
        }
        ++at_;
        return true;
    }
    void Expect(char c)
    {
        if (!Take(c))
        {
            Fail();
        }
    }
    unsigned Hex()
    {
        unsigned value = 0;
        if (at_ + 4 > data_.size())
        {
            Fail();
        }
        auto result = std::from_chars(data_.data() + at_, data_.data() + at_ + 4, value, 16);
        at_ += 4;
        if (result.ec != std::errc{} || result.ptr != data_.data() + at_)
        {
            Fail();
        }
        return value;
    }
    std::string String()
    {
        Expect('"');
        std::string value;
        while (at_ < data_.size())
        {
            char c = data_[at_++];
            if (c == '"')
            {
                if (value.find('\0') != std::string::npos)
                {
                    Fail();
                }
                static_cast<void>(WSPluginRegistry::Wide(WSPluginRegistry::String(value)));
                return value;
            }
            if ((unsigned char)c < 32)
            {
                Fail();
            }
            if (c != '\\')
            {
                value += c;
                continue;
            }
            if (at_ == data_.size())
            {
                Fail();
            }
            char escape = data_[at_++];
            if (escape == 'u')
            {
                unsigned code = Hex();
                if (code >= 0xd800 && code <= 0xdbff)
                {
                    if (data_.compare(at_, 2, "\\u") != 0)
                    {
                        Fail();
                    }
                    at_ += 2;
                    unsigned low = Hex();
                    if (low < 0xdc00 || low > 0xdfff)
                    {
                        Fail();
                    }
                    code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                }
                if (code >= 0xdc00 && code <= 0xdfff)
                {
                    Fail();
                }
                if (code <= 0x7f)
                {
                    value += char(code);
                }
                else
                {
                    if (code > 0xffff)
                    {
                        value += char(0xf0 | (code >> 18));
                        value += char(0x80 | ((code >> 12) & 63));
                    }
                    else if (code > 0x7ff)
                    {
                        value += char(0xe0 | (code >> 12));
                    }
                    else
                    {
                        value += char(0xc0 | (code >> 6));
                    }
                    if (code > 0x7ff)
                    {
                        value += char(0x80 | ((code >> 6) & 63));
                    }
                    value += char(0x80 | (code & 63));
                }
            }
            else
            {
                constexpr char escapes[] = "\"\\/bfnrt";
                auto found = std::strchr(escapes, escape);
                if (!found)
                {
                    Fail();
                }
                value += "\"\\/\b\f\n\r\t"[found - escapes];
            }
        }
        Fail();
    }
    size_t at_ = 0;
    std::string data_;
};

bool WSPluginVersion::Compatible(const WSPluginInfo& info)
{
    std::array<unsigned, 3> required{}, current{NIM_VERSION_MAJOR, NIM_VERSION_MINOR, NIM_VERSION_PATCH};
    auto p = info.minimumNimVersion.data();
    const auto end = p + info.minimumNimVersion.size();
    for (unsigned i = 0; i < 3; ++i)
    {
        auto result = std::from_chars(p, end, required[i]);
        if (result.ec != std::errc{})
        {
            return false;
        }
        p = result.ptr;
        if (i != 2 && (p == end || *p++ != '.'))
        {
            return false;
        }
    }
    return p == end && info.pluginApi == NIM_PLUGIN_API && required <= current;
}

WSPluginInfo WSPluginManager::Inspect(const std::filesystem::path& path)
{
    WSPluginInfo info;
    info.manifest = path;
    try
    {
        if (!path.is_absolute() || path.filename() != "plugin.json" || std::filesystem::is_symlink(path) ||
            std::filesystem::is_symlink(path.parent_path()))
        {
            throw std::runtime_error("Expected absolute plugin.json path");
        }
        info.manifest = std::filesystem::canonical(path);
        auto size = std::filesystem::file_size(info.manifest);
        if (!size || size > 65536)
        {
            throw std::runtime_error("Manifest exceeds 64 KiB or is empty");
        }
        std::ifstream input(info.manifest, std::ios::binary);
        std::string bytes(size, '\0');
        if (!input.read(bytes.data(), size) || bytes.find('\0') != std::string::npos)
        {
            throw std::runtime_error("Cannot read plugin.json");
        }
        WSManifestReader(std::move(bytes)).Parse(info);
        if (!WSPluginVersion::Compatible(info))
        {
            throw std::runtime_error("Incompatible plugin API or minimum NIM version");
        }
        if (!std::filesystem::is_regular_file(info.library) || std::filesystem::is_symlink(info.library) ||
            std::filesystem::canonical(info.library).parent_path() != info.manifest.parent_path())
        {
            throw std::runtime_error("Missing module or link outside plugin directory");
        }
    }
    catch (const std::exception& ex)
    {
        info.diagnostic = ex.what();
    }
    return info;
}

#include "duilib/Portable/Resources.h"
#include <algorithm>
#include <vector>
#include <memory>
#include <archive.h>
#include <archive_entry.h>
#include <openssl/evp.h>
#include <glib.h>
#include <stdexcept>

std::wstring NimResources::Wide(const std::string& text)
{
    static_assert(sizeof(wchar_t) == sizeof(gunichar));
    glong n = 0;
    auto* p = g_utf8_to_ucs4(text.data(), text.size(), nullptr, &n, nullptr);
    if (!p)
    {
        return {};
    }
    std::wstring out(p, p + n);
    g_free(p);
    return out;
}

std::string NimResources::Utf8(const std::wstring& text)
{
    std::vector<gunichar> chars(text.begin(), text.end());
    if (chars.empty())
    {
        return {};
    }
    auto* p = g_ucs4_to_utf8(chars.data(), chars.size(), nullptr, nullptr, nullptr);
    if (!p)
    {
        return {};
    }
    std::string out(p);
    g_free(p);
    return out;
}

// 在内存中校验并解压布局，绝不回退到当前目录下的同名文件。
void NimResources::Load(const unsigned char* bytes, size_t size, const unsigned char* digest)
{
    unsigned char actual[EVP_MAX_MD_SIZE]{};
    unsigned length = 0;
    if (!bytes || !digest || !EVP_Digest(bytes, size, actual, &length, EVP_sha256(), nullptr) || length != 32 ||
        !std::equal(actual, actual + 32, digest))
    {
        throw std::runtime_error("Invalid UI resource digest");
    }
    std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
    auto* a = reader.get();
    if (!a || archive_read_support_format_zip(a) != ARCHIVE_OK ||
        archive_read_open_memory(a, bytes, size) != ARCHIVE_OK)
    {
        throw std::runtime_error("Cannot open UI resources");
    }
    std::map<std::string, std::string> verified, assets;
    archive_entry* entry = nullptr;
    int status;
    const std::string prefix = "themes/default/";
    while ((status = archive_read_next_header(a, &entry)) == ARCHIVE_OK)
    {
        const std::string path = archive_entry_pathname(entry);
        bool layout = path.rfind(prefix, 0) == 0 && path.size() >= 4 && path.substr(path.size() - 4) == ".xml";
        const auto len = archive_entry_size(entry);
        if (!layout && (len <= 0 || len > 64 * 1024 * 1024))
        {
            continue;
        }
        if (len <= 0 || (layout && len > 4194304) || path.find("../") != std::string::npos)
        {
            throw std::runtime_error("Invalid UI entry");
        }
        auto& store = layout ? verified : assets;
        std::string content(len, '\0');
        if (archive_read_data(a, content.data(), content.size()) != len ||
            !store.emplace(layout ? path.substr(prefix.size()) : path, std::move(content)).second)
        {
            throw std::runtime_error("Cannot read UI entry");
        }
    }
    if (status != ARCHIVE_EOF || verified.empty())
    {
        throw std::runtime_error("No embedded layouts");
    }
    layouts_.swap(verified);
    files_.swap(assets);
}

const std::string& NimResources::Layout(const std::string& path) const
{
    auto name = path;
    std::replace(name.begin(), name.end(), '\\', '/');
    auto it = layouts_.find(name);
    if (it == layouts_.end())
    {
        throw std::runtime_error("Missing UI layout: " + name);
    }
    return it->second;
}

std::vector<unsigned char> NimResources::Read(const std::string& path) const
{
    const std::string prefix = "themes/default/";
    if (path.rfind(prefix, 0) == 0)
    {
        auto it = layouts_.find(path.substr(prefix.size()));
        if (it != layouts_.end())
        {
            return {it->second.begin(), it->second.end()};
        }
    }
    auto it = files_.find(path);
    if (it == files_.end())
    {
        return {};
    }
    return {it->second.begin(), it->second.end()};
}

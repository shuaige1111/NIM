#pragma once
#include <cstddef>
#include <map>
#include <string>

class NimResources
{
  public:
    void Load(const unsigned char* bytes, size_t size, const unsigned char* digest);
    const std::string& Layout(const std::string& path) const;
    static std::wstring Wide(const std::string& utf8);
    static std::string Utf8(const std::wstring& wide);

  private:
    std::map<std::string, std::string> layouts_;
};

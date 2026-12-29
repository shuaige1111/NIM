#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <vector>

class NimResources
{
  public:
    void Load(const unsigned char* bytes, size_t size, const unsigned char* digest);
    std::vector<unsigned char> Read(const std::string& path) const;
    const std::string& Layout(const std::string& path) const;
    static std::wstring Wide(const std::string& utf8);
    static std::string Utf8(const std::wstring& wide);

  private:
    std::map<std::string, std::string> layouts_, files_;
};

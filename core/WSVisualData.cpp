#include "WSVisualData.h"
#include "qrcodegen.h"
#include <algorithm>
#include <cmath>

// 仅复制实际显示的点，放不下的部分合并到最后一项。
WSVisualData::Chart WSVisualData::Fit(const Series& series, std::size_t limit, const std::wstring& otherLabel)
{
    Chart result;
    if (!limit)
    {
        return result;
    }
    const auto count = series.size() > limit ? limit - 1 : series.size();
    auto& points = result.points;
    points.assign(series.begin(), series.begin() + count);
    if (count < series.size())
    {
        double remainder = 0;
        for (std::size_t i = count; i < series.size(); ++i)
        {
            if (std::isfinite(series[i].second))
            {
                remainder += series[i].second;
            }
        }
        points.emplace_back(otherLabel, remainder);
    }
    for (auto& point : points)
    {
        if (!std::isfinite(point.second))
        {
            point.second = 0;
        }
        const auto magnitude = std::abs(point.second);
        result.total += magnitude;
        result.peak = (std::max)(result.peak, magnitude);
    }
    if (!std::isfinite(result.total))
    {
        return {};
    }
    return result;
}

// 编码失败时清掉上一次结果，防止显示旧链接。
bool WSVisualData::QrCode::Encode(const std::string& utf8)
{
    matrix_.clear();
    if (utf8.empty() || utf8.find('\0') != std::string::npos)
    {
        return false;
    }
    std::vector<std::uint8_t> scratch(qrcodegen_BUFFER_LEN_MAX);
    matrix_.resize(scratch.size());
    if (qrcodegen_encodeText(utf8.c_str(), scratch.data(), matrix_.data(), qrcodegen_Ecc_QUARTILE,
                             qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true))
    {
        return true;
    }
    matrix_.clear();
    return false;
}

int WSVisualData::QrCode::Size() const noexcept
{
    return matrix_.empty() ? 0 : qrcodegen_getSize(matrix_.data());
}

bool WSVisualData::QrCode::IsDark(int x, int y) const noexcept
{
    return !matrix_.empty() && qrcodegen_getModule(matrix_.data(), x, y);
}

#include "QtRocket/print/AbstractPrintStrategy.h"

#include <cmath>
#include <set>

#include "QtRocket/print/PageFitLayout.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::AbstractPrintStrategy
{

bool fitsOnOnePage(const PageSize& pageSize, double width, double height) noexcept
{
    // double wPage = pageSize.getWidth() - PageFitPrintStrategy.MARGIN * 2: a float minus an int,
    // float arithmetic, then widened.
    constexpr int kMargins = PageFitLayout::kMargin * 2;
    const auto    wPage    = static_cast<double>(pageSize.width - static_cast<float>(kMargins));
    const auto    hPage    = static_cast<double>(pageSize.height - static_cast<float>(kMargins));

    const int wRatio = MathUtil::javaIntCast(std::ceil(width / wPage));
    const int hRatio = MathUtil::javaIntCast(std::ceil(height / hPage));

    return wRatio <= 1 && hRatio <= 1;
}

bool shouldPrintStage(const std::set<int>& stages, int stageNumber)
{
    return stages.contains(stageNumber);
}

}  // namespace QtRocket::AbstractPrintStrategy

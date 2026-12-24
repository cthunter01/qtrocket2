#include "QtRocket/print/FinMarkingGuideStrategy.h"

#include <cmath>

#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::FinMarkingGuideStrategy
{

bool fitsOnOnePage(const PageSize& pageSize, double width, double height) noexcept
{
    const auto wPage = static_cast<double>(pageSize.width);
    const auto hPage = static_cast<double>(pageSize.height);

    const int wRatio = MathUtil::javaIntCast(std::ceil(width / wPage));
    const int hRatio = MathUtil::javaIntCast(std::ceil(height / hPage));

    return wRatio <= 1 && hRatio <= 1;
}

Layout layoutOf(const FinMarkingGuide& guide, const PageSize& pageSize) noexcept
{
    // OpenRocket bug 194: Java prints a guide that draws nothing on a page of its own, which
    // stays blank (FinMarkingGuideStrategy.java:107-114: JComponent.print() paints nothing for a
    // size that is not positive, and the page is started anyway). No page here.
    if (guide.getWidth() <= 0 || guide.getHeight() <= 0)
    {
        return Layout::NONE;
    }
    if (fitsOnOnePage(pageSize, guide.getWidth(), guide.getHeight()))
    {
        return Layout::ONE_PAGE;
    }
    return Layout::TILED;
}

}  // namespace QtRocket::FinMarkingGuideStrategy

#include "QtRocket/print/PrintStroke.h"

#include <utility>
#include <vector>

#include "QtRocket/util/BugError.h"

namespace QtRocket
{

PrintStroke::PrintStroke(float width)
  : PrintStroke(width, Cap::SQUARE, Join::MITER, kDefaultMiterLimit, {}, 0.0F)
{
}

PrintStroke::PrintStroke(float width, Cap cap, Join join)
  : PrintStroke(width, cap, join, kDefaultMiterLimit, {}, 0.0F)
{
}

PrintStroke::PrintStroke(float width, Cap cap, Join join, float miterLimit)
  : PrintStroke(width, cap, join, miterLimit, {}, 0.0F)
{
}

PrintStroke::PrintStroke(float width, Cap cap, Join join, float miterLimit, std::vector<float> dash,
                         float dashPhase)
  : m_width(width),
    m_cap(cap),
    m_join(join),
    m_miterLimit(miterLimit),
    m_dash(std::move(dash)),
    m_dashPhase(dashPhase)
{
    // BasicStroke's checks, in its order ("negative width", "miter limit < 1", "negative dash
    // phase", "negative dash length", "dash lengths all zero"); a NaN passes them, as in Java.
    if (m_width < 0.0F)
    {
        bug("negative width");
    }
    if (m_join == Join::MITER && m_miterLimit < 1.0F)
    {
        bug("miter limit < 1");
    }
    if (m_dash.empty())
    {
        return;
    }
    if (m_dashPhase < 0.0F)
    {
        bug("negative dash phase");
    }
    bool allZero = true;
    for (const float length : m_dash)
    {
        if (length > 0.0F)
        {
            allZero = false;
        }
        else if (length < 0.0F)
        {
            bug("negative dash length");
        }
    }
    if (allZero)
    {
        bug("dash lengths all zero");
    }
}

}  // namespace QtRocket

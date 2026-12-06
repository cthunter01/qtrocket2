#include "QtRocket/figure3d/Matrix3f.h"

#include "QtRocket/figure3d/Matrix4f.h"

namespace QtRocket
{

Matrix3f& Matrix3f::set(const Matrix4f& m) noexcept
{
    m_values = {m.m00(), m.m01(), m.m02(), m.m10(), m.m11(), m.m12(), m.m20(), m.m21(), m.m22()};
    return *this;
}

}  // namespace QtRocket

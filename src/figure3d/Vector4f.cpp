#include "QtRocket/figure3d/Vector4f.h"

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Matrix4f.h"

namespace QtRocket
{

using JomlMath::fma;

Vector4f& Vector4f::mul(const Matrix4f& mat) noexcept
{
    return mul(mat, *this);
}

Vector4f& Vector4f::mul(const Matrix4f& mat, Vector4f& dest) const noexcept
{
    const int properties = mat.properties();
    if ((properties & Matrix4f::kPropertyIdentity) != 0)
    {
        return dest.set(*this);
    }
    const float px = x;
    const float py = y;
    const float pz = z;
    const float pw = w;
    if ((properties & Matrix4f::kPropertyTranslation) != 0)
    {
        // mulTranslation
        dest.x = fma(mat.m30(), pw, px);
        dest.y = fma(mat.m31(), pw, py);
        dest.z = fma(mat.m32(), pw, pz);
        dest.w = pw;
        return dest;
    }
    if ((properties & Matrix4f::kPropertyAffine) != 0)
    {
        // mulAffine
        dest.x = fma(mat.m00(), px, fma(mat.m10(), py, fma(mat.m20(), pz, mat.m30() * pw)));
        dest.y = fma(mat.m01(), px, fma(mat.m11(), py, fma(mat.m21(), pz, mat.m31() * pw)));
        dest.z = fma(mat.m02(), px, fma(mat.m12(), py, fma(mat.m22(), pz, mat.m32() * pw)));
        dest.w = pw;
        return dest;
    }
    // mulGeneric
    dest.x = fma(mat.m00(), px, fma(mat.m10(), py, fma(mat.m20(), pz, mat.m30() * pw)));
    dest.y = fma(mat.m01(), px, fma(mat.m11(), py, fma(mat.m21(), pz, mat.m31() * pw)));
    dest.z = fma(mat.m02(), px, fma(mat.m12(), py, fma(mat.m22(), pz, mat.m32() * pw)));
    dest.w = fma(mat.m03(), px, fma(mat.m13(), py, fma(mat.m23(), pz, mat.m33() * pw)));
    return dest;
}

}  // namespace QtRocket

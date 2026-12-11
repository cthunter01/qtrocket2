#include "QtRocket/gui/widgets/DataTypeAdapter.h"

#include <string>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/DataType.h"

namespace QtRocket::Gui
{

std::string DataTypeAdapter::sortKey(const DataType& type) const
{
    return QtStrings::toUtf8(text(type));
}

}  // namespace QtRocket::Gui

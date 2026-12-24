#include "QtRocket/file/rocksim/RockSimHandler.h"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/RockSimContentHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"

// RockSimHandler: the document element of a .rkt file.

namespace
{

using QtRocket::ElementHandler;
using QtRocket::Result;
using QtRocket::RockSimContentHandler;
using QtRocket::RockSimHandler;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::warningTexts;

using Texts = std::vector<std::string>;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* rootHandlerOf(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

TEST(RockSimHandler, TheDocumentElementIsReadByTheContentHandler)
{
    HandlerFixture fixture;
    RockSimHandler handler(fixture.context());
    WarningSet     warnings;
    EXPECT_NE(dynamic_cast<RockSimContentHandler*>(
                  rootHandlerOf(handler.openElement("RockSimDocument", {}, warnings))),
              nullptr);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(handler.getDocument(), &fixture.document());
}

// OpenRocket's warning for E13-unknown-root.rkt, which loads as the empty rocket.
TEST(RockSimHandler, AnyOtherDocumentElementIsIgnoredWithAWarning)
{
    HandlerFixture fixture;
    RockSimHandler handler(fixture.context());
    WarningSet     warnings;
    EXPECT_EQ(rootHandlerOf(handler.openElement("RockSimDocumentX", {}, warnings)), nullptr);
    EXPECT_EQ(rootHandlerOf(handler.openElement("rocksimdocument", {}, warnings)), nullptr);
    EXPECT_EQ(warningTexts(warnings), (Texts{"Unknown element RockSimDocumentX, ignoring.",
                                             "Unknown element rocksimdocument, ignoring."}));
}

// XML has one document element; the handler would ignore a second.
TEST(RockSimHandler, ASecondDocumentElementIsIgnoredWithAWarning)
{
    HandlerFixture        fixture;
    RockSimHandler        handler(fixture.context());
    WarningSet            warnings;
    ElementHandler* const first =
        rootHandlerOf(handler.openElement("RockSimDocument", {}, warnings));
    EXPECT_NE(first, nullptr);
    EXPECT_EQ(rootHandlerOf(handler.openElement("RockSimDocument", {}, warnings)), nullptr);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"Multiple document elements found, ignoring later ones."}));
}

TEST(RockSimHandler, AContextWithoutADocumentHasNone)
{
    const QtRocket::DocumentLoadingContext context;
    const RockSimHandler                   handler(context);
    EXPECT_EQ(handler.getDocument(), nullptr);
}

}  // namespace

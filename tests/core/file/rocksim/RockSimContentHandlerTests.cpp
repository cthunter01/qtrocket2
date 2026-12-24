#include "QtRocket/file/rocksim/RockSimContentHandler.h"

#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/RocketDesignHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"

// RockSimContentHandler: the content of a <RockSimDocument>.

namespace
{

using QtRocket::ElementHandler;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RocketDesignHandler;
using QtRocket::RockSimContentHandler;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* contentHandlerOf(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

TEST(RockSimContentHandler, OpensTheDesignInformationTheVersionAndTheDesign)
{
    HandlerFixture        fixture;
    RockSimContentHandler handler(fixture.context());
    WarningSet            warnings;
    EXPECT_EQ(contentHandlerOf(handler.openElement("DesignInformation", {}, warnings)), &handler);
    EXPECT_EQ(contentHandlerOf(handler.openElement("FileVersion", {}, warnings)),
              &PlainTextHandler::instance());
    EXPECT_NE(dynamic_cast<RocketDesignHandler*>(
                  contentHandlerOf(handler.openElement("RocketDesign", {}, warnings))),
              nullptr);
    // A RockSim file imports no simulation.
    EXPECT_EQ(contentHandlerOf(handler.openElement("SimulationResultsList", {}, warnings)),
              nullptr);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(&handler.getDocument(), &fixture.document());
}

TEST(RockSimContentHandler, KeepsTheFileVersionAndSaysNothingOfAnyText)
{
    HandlerFixture        fixture;
    RockSimContentHandler handler(fixture.context());
    EXPECT_EQ(handler.getVersion(), std::nullopt);
    const HandlerRun run =
        runHandler(handler,
                   "<RockSimDocument>text<FileVersion>4</FileVersion><DesignInformation>more"
                   "</DesignInformation><Other>x</Other></RockSimDocument>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_TRUE(run.texts().empty());
    EXPECT_EQ(handler.getVersion(), std::optional<std::string>("4"));
}

TEST(RockSimContentHandler, ReadsTheRocketDesignIntoTheDocumentsRocket)
{
    HandlerFixture        fixture;
    RockSimContentHandler handler(fixture.context());
    const HandlerRun      run =
        runHandler(handler,
                   "<RockSimDocument><DesignInformation><RocketDesign><Name>Pod Test</Name>"
                   "<Stage3Parts/></RocketDesign></DesignInformation></RockSimDocument>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(fixture.rocket().getName(), "Pod Test");
    EXPECT_EQ(fixture.rocket().getChildCount(), 1U);
}

TEST(RockSimContentHandler, AContextWithoutADocumentIsAProgrammingError)
{
    const QtRocket::DocumentLoadingContext context;
    EXPECT_THROW(RockSimContentHandler{context}, QtRocket::BugError);
}

}  // namespace

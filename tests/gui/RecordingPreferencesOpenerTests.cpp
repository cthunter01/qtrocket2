#include "RecordingPreferencesOpener.h"

#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/util/PreferencesTab.h"

// The tests' opener of the preferences dialog: it opens nothing and records the requests.

namespace QtRocket::Gui::Test
{

namespace
{

using RecordingPreferencesOpenerTest = GuiTest;
using Request                        = RecordingPreferencesOpener::Request;

TEST_F(RecordingPreferencesOpenerTest, RecordsTheRequests)
{
    const std::unique_ptr<OpenRocketDocument> first  = OpenRocketDocumentFactory::createNewRocket();
    const std::unique_ptr<OpenRocketDocument> second = OpenRocketDocumentFactory::createNewRocket();
    RecordingPreferencesOpener                opener;
    opener.showPreferences(*first, PreferencesTab::MATERIALS);
    opener.showPreferences(*second, PreferencesTab::GENERAL);
    EXPECT_EQ(opener.requests(),
              (std::vector<Request>{{.document = first.get(), .tab = PreferencesTab::MATERIALS},
                                    {.document = second.get(), .tab = PreferencesTab::GENERAL}}));
}

}  // namespace

}  // namespace QtRocket::Gui::Test

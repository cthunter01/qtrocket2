#pragma once

// What the unit tests of the design report's model share (DesignReportTests,
// DesignReportFigureTests, DesignReportPhysicsTests, DesignReportSimulationsTests): the designs of
// the golden family print-report by their case names, loaded as the family's generator loads
// them, the papers the family prints on, and a report's texts.

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/PrintReportGoldens.h"

namespace QtRocket::Test
{

/// The family's design report case @p name ("report-slim", "example-a-simple-model-rocket"), or
/// after a failure of the current test an empty one.
[[nodiscard]] inline PrintReportCase designReportCaseNamed(std::string_view name)
{
    for (const PrintReportCase& reportCase : printReportCases(kPrintReportDesignReport))
    {
        if (reportCase.name == name)
        {
            return reportCase;
        }
    }
    ADD_FAILURE() << "no design report case " << name;
    return {};
}

/// The design of the family's design report case @p name, loaded without presets and settled.
[[nodiscard]] inline Result<LoadedDocument> loadDesignReportDesign(std::string_view name)
{
    return loadPrintReportDesign(designReportCaseNamed(name));
}

/// US Letter, 612 by 792 points.
[[nodiscard]] inline PageSize designReportLetter() noexcept
{
    return paperPageSize(PaperSize::LETTER);
}

/// A4, 595 by 842 points.
[[nodiscard]] inline PageSize designReportA4() noexcept
{
    return paperPageSize(PaperSize::A4);
}

/// A3 turned, 1191 by 842 points.
[[nodiscard]] inline PageSize designReportA3Landscape() noexcept
{
    return orient(PaperOrientation::LANDSCAPE, paperPageSize(PaperSize::A3));
}

/// The texts of @p items, in their order.
[[nodiscard]] inline std::vector<std::string> designReportTextsOf(std::span<const PrintItem> items)
{
    std::vector<std::string> texts;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT)
        {
            texts.emplace_back(item.textString());
        }
    }
    return texts;
}

/// The texts of every page of @p pages, in their order.
[[nodiscard]] inline std::vector<std::string> designReportTextsOf(
    std::span<const std::vector<PrintItem>> pages)
{
    std::vector<std::string> texts;
    for (const std::vector<PrintItem>& page : pages)
    {
        for (std::string& text : designReportTextsOf(std::span<const PrintItem>{page}))
        {
            texts.push_back(std::move(text));
        }
    }
    return texts;
}

/// Where the first text @p text of @p items starts; (-1, -1) after a failure of the current test
/// when there is none.
[[nodiscard]] inline Point2D designReportTextOrigin(std::span<const PrintItem> items,
                                                    std::string_view           text)
{
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT && item.textString() == text)
        {
            return item.origin();
        }
    }
    ADD_FAILURE() << "no text \"" << text << "\"";
    return {-1.0, -1.0};
}

/// The text right of the first text @p label of @p items on its line (the value of a data line
/// or of a table's row: the nearest text on the same baseline); empty after a failure of the
/// current test when there is none.
[[nodiscard]] inline std::string designReportTextAfter(std::span<const PrintItem> items,
                                                       std::string_view           label)
{
    const PrintItem* labelItem = nullptr;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT && item.textString() == label)
        {
            labelItem = &item;
            break;
        }
    }
    const PrintItem* next = nullptr;
    for (const PrintItem& item : items)
    {
        if (labelItem == nullptr || item.kind() != PrintItem::Kind::TEXT ||
            item.origin().y != labelItem->origin().y || item.origin().x <= labelItem->origin().x)
        {
            continue;
        }
        if (next == nullptr || item.origin().x < next->origin().x)
        {
            next = &item;
        }
    }
    if (next == nullptr)
    {
        ADD_FAILURE() << "no text after \"" << label << "\"";
        return {};
    }
    return std::string{next->textString()};
}

}  // namespace QtRocket::Test

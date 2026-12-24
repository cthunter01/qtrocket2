#pragma once

#include <string_view>

#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class Attachment;
class DocumentLoadingContext;

/// Builds the appearance of a RockSim part from the elements RockSim writes for it (OpenRocket's
/// file/rocksim/importt/RockSimAppearanceBuilder): BaseHandler hands it every element it
/// closes (processElement()), and gives an external component getAppearance() at the end.
///
/// processElement() reads:
/// - <Texture>: the texture, parts separated by '|', each "name=(value)" or "name(value)"
///   (parseTexture(), RockSimAppearanceBuilder.java:53-128): "file" the image file, "position"
///   the offset, "origin" the centre and "scale" the scale (each the first two of numbers
///   separated by ','), "repeat", "preventseam", "flips" and "flipr" (each true for "1"), and
///   "interpolate" and "flipt", read and not used. Afterwards "repeat" makes the edge mode
///   REPEAT, "preventseam" MIRROR, and the scale and offset are flipped in V unless "flips" and
///   in U unless "flipr". The flags "repeat" and "preventseam" stay set for a later <Texture>,
///   the others do not.
/// - <Opacity>: the paint's opacity (AppearanceBuilder::setOpacity()).
/// - <DiffuseColor>: the paint (parseColor()).
/// - <Ambient>, <Diffuse>, <Specular>, <AbientColor> (RockSim's spelling), <SpecularColor>,
///   <UseSingleColor> and <SimpleColorModel> are ignored, and so is every other element.
/// What fails gives the warning "Could not convert <element> value of <content>: <message>"
/// with the message of Java's exception, as the JDK words it ("Index 1 out of bounds for length
/// 1", "begin 0, end -1, length 7", `For input string: "x"`, "empty String";
/// JavaExceptionMessages and DocumentConfig::parseDouble()), and what the element set before
/// the failure stays set. The numbers of an appearance are taken as Java takes them, a NaN and
/// an infinity included: they are no input of a simulation (as AppearanceHandler's).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 178: Java attaches the image of an existing "file" under the name "file"
///   (RockSimAppearanceBuilder.java:74-76: getAttachment(name) for getAttachment(value)), so
///   the decal is a missing image "decals/file", and it asks whether the file exists against
///   the current directory of the process. Here the image is the file the texture names, read
///   by the rule of the .ork loader's decals (decision D8 of 2026-10-14,
///   AppearanceHandler::readableImage()): a design whose images are files reads one only by a
///   relative path inside its own directory, and a name the rule refuses (an absolute path, as
///   RockSim writes them, a path that leaves the directory, any path of a design without a
///   directory) gives LoaderWarnings::decalFileOutsideDesign() (on Windows a name of a device
///   LoaderWarnings::decalFileOfDeviceName()) and no image. A file the rule takes that is not
///   there, or is no regular file (a directory, which Java's File.exists() takes too), is passed
///   over without a word, as Java passes over a file it does not find; a regular file is the
///   decal, registered with the document under the name the registry gives it ("decals/<file
///   name>"). The images of an archive are its entries, whatever their names (as the .ork
///   loader's decals of an archive), taken only when the archive gives their contents
///   (RockSimAttachmentFactory::hasImage(), which reads the archive once for a load of
///   RockSimLoader; with the attachments of a context the loader did not make, the attachment is
///   read): an entry the archive does not have, or cannot give, is passed over without a word,
///   as a file that is not there, so that the design gets no image a save cannot write. Java
///   looks for a file of the current directory, which has nothing to do with the archive. The
///   document's images are bounded as the .ork loader's (DocumentConfig::kMaxDecalImages,
///   LoaderWarnings::tooManyDecalImages()), after the image is found.
/// - OpenRocket bug 176: a colour with a channel outside 0 to 255 is refused (parseColor()); the
///   warning of a <DiffuseColor> has java.awt.Color's message for it, which Java's ORColor
///   does not check.
/// - The indices of the messages count UTF-16 code units, as Java's String does; the value of
///   a part that does not end in ')' loses its last character, which for a character beyond
///   U+FFFF is the whole character here and half of it (one surrogate) in Java.
/// - The context is a reference that must outlive the builder (Java: may be null, until a
///   texture names a file); a texture that names a file is a BugError without a document.
class RockSimAppearanceBuilder : public AppearanceBuilder
{
public:
    /// A builder with AppearanceBuilder's defaults, for a part of a file loaded with
    /// @p context, which must outlive it.
    explicit RockSimAppearanceBuilder(const DocumentLoadingContext& context);

    /// Reads the element @p element, whose text is @p content (see the class comment).
    void processElement(std::string_view element, std::string_view content, WarningSet& warnings);

    /// The colour RockSim writes as @p s (RockSimAppearanceBuilder.java:134-156): "blue",
    /// "white", "red", "green" and "black" (compared exactly), else "rgb(r,g,b)": "rgb(" and
    /// every ')' taken out, the rest split at ',' (String.split: trailing empty fields dropped)
    /// and the first three read by Integer.parseInt, in order. The failure is
    /// ErrorCode::INVALID_ARGUMENT with the message of Java's exception: a NumberFormatException's
    /// (`For input string: "x"`), an ArrayIndexOutOfBoundsException's for fewer than three
    /// fields ("Index 2 out of bounds for length 2"), and, OpenRocket bug 176, java.awt.Color's
    /// "Color parameter outside of expected range: Red Green Blue" (the channels that are out,
    /// in that order) for a channel outside 0 to 255, which Java's ORColor stores.
    [[nodiscard]] static Result<Color> parseColor(std::string_view s);

    /// @p c with its red, green and blue channels times @p w, each truncated as Java's (int)
    /// cast, and its alpha as it is (Java: weight(), which nothing of OpenRocket calls).
    [[nodiscard]] static Color weight(const Color& c, double w) noexcept;

    /// Whether a <Texture> said "preventseam=(1)" (it stays so for a later texture).
    [[nodiscard]] bool isPreventSeam() const noexcept { return m_preventSeam; }
    void               setPreventSeam(bool preventSeam) noexcept { m_preventSeam = preventSeam; }

    /// Whether a <Texture> said "repeat=(1)" (it stays so for a later texture).
    [[nodiscard]] bool isRepeat() const noexcept { return m_repeat; }
    void               setRepeat(bool repeat) noexcept { m_repeat = repeat; }

private:
    /// Reads a <Texture> (see the class comment): the failure has the message of Java's
    /// exception, and what came before it stays set.
    [[nodiscard]] Result<void> parseTexture(std::string_view s, WarningSet& warnings);
    /// One "name=(value)" of a texture.
    [[nodiscard]] Result<void> parseTexturePart(std::string_view part, WarningSet& warnings);
    /// The image of "file=(value)" (OpenRocket bug 178; see the class comment).
    /// @throws BugError when the context has no document
    void attachImage(std::string_view value, WarningSet& warnings);
    /// Whether the image @p attachment, which the document does not have yet, can be read: a
    /// regular file, or an entry the archive gives (see the class comment).
    [[nodiscard]] bool isGiven(const Attachment& attachment) const;

    bool                          m_preventSeam{false};
    bool                          m_repeat{false};
    const DocumentLoadingContext* m_context;
    /// The flags of the texture being read, which a later texture does not see.
    bool m_flipr{false};
    bool m_flips{false};
};

}  // namespace QtRocket

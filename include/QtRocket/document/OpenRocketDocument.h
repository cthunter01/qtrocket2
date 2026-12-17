#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/document/DecalRegistry.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

class Attachment;
class DecalImage;
class FlightConfiguration;
class FlightConfigurationId;
class FlightDataType;
class Preferences;
class Rocket;
class RocketComponent;
class Simulation;

/// A whole design as the user edits and saves it (OpenRocket's document/OpenRocketDocument): the
/// rocket, its simulations, the custom expressions, the document preferences and materials, the
/// decal images, the file it was read from with its storage options, and the undo history.
///
/// The rocket: the document owns it and keeps the one Rocket object for its whole life (undo and
/// redo load a state into it), so a Rocket* or Rocket& of the document stays valid, while every
/// component and every FlightConfiguration is replaced by an undo or a redo. The constructor
/// does what Java's does, in its order: it sets the rocket's document, enables the rocket's
/// events (so a rocket is filled with its events enabled while a file loads), clears the undo
/// history and then starts to listen to the rocket and to the document preferences.
///
/// The simulations: the list holds them by std::shared_ptr, because an undo or redo that changes
/// their number replaces every object of the list and the callers keep the old ones (Java: the
/// garbage collector). A simulation refers to the document's rocket without owning it, so it
/// must not be used once the document is gone. The document listens to a simulation
/// (Simulation::changed()) from the moment it enters the list until it leaves it.
///
/// Change notification, three signals and one for errors:
/// - undoRedoChanged() (Java: UndoRedoListener.setAllValues()): what undo and redo would do may
///   have changed.
/// - documentChanged() (Java: DocumentChangeListener.documentChanged()): see DocumentChangeEvent
///   for the kinds and the sources.
/// - documentSaving() (Java: DocumentChangeListener.documentSaving()): emitted by whoever saves
///   the document, through fireDocumentSavingEvent(), before it reads it.
/// - undoErrorOccurred(): see "Undo errors" below.
/// What the document emits, in order (U = undoRedoChanged, D = documentChanged of kind DOCUMENT,
/// S = of kind SIMULATION, with the source in parentheses):
/// - a change event of the rocket: U D(component) D(component). Java's rocket calls the
///   document twice for one event, as a ComponentChangeListener and as a StateChangeListener,
///   and so does this. The first call drops the redo states and labels the undo step, unless the
///   event is an undo change; the second draws the document's modification id. So isSaved() is
///   still what it was during the first D and false during the second.
/// - a change of a simulation in the list: D(simulation), preceded by U when the change makes
///   an undo step (see "Undo");
/// - addSimulation() and removeSimulation(): U S(simulation), after the rocket's events when
///   the simulation's flight configuration had to be created;
/// - undo() and redo(): the rocket's U D(rocket) D(rocket), a D(simulation) for a simulation
///   that tells of the other values its options were restored to, S(document), U;
/// - a change of a document preference: D(preferences);
/// - removeDecal(): the events of the components that lose the image, then D(document);
/// - a change of a registered decal image: the events of the components that use it;
/// - setCustomExpressions(), importCustomExpressions() and removeCustomExpression() that change
///   the list: D(document);
/// - clearUndo(): U; addUndoPosition(), startUndo(), stopUndo(), importDecalImage() and
///   addCustomExpression(): nothing.
/// A slot may change the document, with the care a listener needs in Java too. Three things it
/// must not do:
/// - destroy the document;
/// - make the simulation whose change it is told of leave the list, unless somebody else holds
///   that simulation;
/// - call undo() or redo() while the document delivers an event of the rocket, loads a state
///   (the events of an undo or redo) or walks the components for a decal (removeDecal(), a
///   changed image): either would free the components the event names and replace the state
///   that is being loaded. This one is checked: the call throws a BugError before it changes
///   anything. (Java keeps the replaced components alive and only invalidates them, and its
///   iterators throw a ConcurrentModificationException.) A slot of the rocket itself must not
///   do it either, which the document cannot check. Elsewhere (a slot of a simulation's
///   change, of a change of the list, of undoErrorOccurred()) undo() and redo() are not refused.
/// A slot that changes the component tree while removeDecal() or a changed image walks it ends
/// that walk with a BugError when it returns, before the walk touches a component again (Java:
/// the ConcurrentModificationException of the iterator). And a slot that takes the component
/// an event names out of the tree keeps it until the event is delivered: the later slots and
/// the second emission still name it (Java: the collector keeps it).
///
/// Saved or not: the document has a modification id, drawn anew by every rocket event,
/// simulation change, preference change, change of the simulation list and change of the custom
/// expressions through setCustomExpressions() (OpenRocket bug 151, see there; also through
/// importCustomExpressions() and removeCustomExpression(), which call it), and remembers the
/// id it was saved with (setSaved()). Both start invalid, so a new document is saved until
/// something changes, and setSaved(false) of a document nothing has changed leaves it saved.
/// Undo never makes a document saved again. Removing a decal image that no component uses,
/// registering a document material and addCustomExpression() (the loader's) do not make it
/// unsaved, as in Java.
///
/// Undo: the history is a list of states (a copy of the rocket, copies of the simulations and
/// the description of the step that leads away from the state) and a position in it. The
/// document is "clean" when the rocket has the modification id of the state at the position and
/// the simulations equal that state's (pairwise Simulation::operator==, which ignores the
/// status and everything simulated), else "dirty".
/// - addUndoPosition(description) is called before an action that is to be undone as one: when
///   the document is dirty the current state is appended and becomes the position; in either
///   case the description is the one the next change gets. Called twice without a change in
///   between, only the second call counts. The history is trimmed to kUndoLevels + 1 states when
///   it has grown beyond kUndoLevels + kUndoMargin.
/// - startUndo(description) and stopUndo() bracket a time-limited action: stopUndo() puts the
///   description back that was in force before startUndo(). They cannot be nested.
/// - A change of the rocket (not one made by undo or redo), of the simulation list or of a
///   simulation that makes the list differ from the state's drops the redo states and labels the
///   state at the position with the description. A change of a simulation that leaves the
///   document clean (a run, a new status) makes no undo step: the state's copy of that
///   simulation is refreshed instead, so that an undo back to this state brings the results
///   along.
/// - undo() and redo() load a state into the rocket (Rocket::loadFrom()), first putting the
///   imported decal images into the registry's list or taking them out as the state had them
///   (see "Imported decal images"), and into the simulations: Simulation::loadFrom() by
///   position when their number is the same, else new simulations made from the state's (the
///   list is replaced: see "The simulations"). As in Java the history is asked again for the
///   simulations once the rocket is loaded: when a slot of the rocket's event changed the
///   history (clearUndo(), addUndoPosition()), the simulations are loaded from the state that
///   is at the position then, which leaves them as they are.
/// As in Java, the simulations an undo or redo makes do not emit changed() when their options
/// change (Simulation::cloneForUndo()), so such a change is noticed only with the next event.
///
/// Undo errors: where Java logs an inconsistency of the undo calls, tells the user once per run
/// through the application's error handler and carries on, the document emits
/// undoErrorOccurred() with the text Java gives the handler ("Undo/Redo error: " and the error)
/// and carries on in the same way: undo() or redo() that is not available (only U is emitted),
/// addUndoPosition(), startUndo(), undo() or redo() while a description is stored by
/// startUndo(), and "undo position inconsistency" (the document is dirty although redo states
/// exist, which a change of a simulation the document does not hear of brings about, since one it
/// hears removes the redo states; in Java a change of a simulation's extension list is one, which
/// QtRocket announces through Simulation::notifyExtensionsChanged(), OpenRocket bug 136). They
/// are not BugErrors: a caller can run into each of them. A slot of the signal may change the
/// document, clear the undo history for one: undo() and redo() look again after the error of a
/// stored description and, when there is nothing left to undo or redo, emit undoRedoChanged()
/// and return.
///
/// Document materials: the materials the components of the rocket were given that belong to the
/// document (Material::isDocumentMaterial()). The document adds each one when the rocket
/// announces it (Rocket::documentMaterialSet(), the moment Java registers it), in a
/// MaterialStorage of its own; an equal material is not added twice, and nothing removes one
/// but removeMaterial() of that storage. The order of getDocumentMaterials().allMaterials() is
/// the order a saver writes.
///
/// Decal images: the document's registry keeps them by name, and a rocket/Decal names its image.
/// When a registered image says that it changed (DecalImage::fireChangeEvent()), every component
/// whose outside appearance names it fires TEXTURE_CHANGE, and once more when its inside
/// appearance does. An image that removeDecal() took out of the list is kept by the registry
/// and its name stays taken (see DecalRegistry, "Removed images"), because an undo of the
/// removal puts the name back on the components: findDecalImage() then still gives the image
/// with its bytes, although getDecalList() does not list it (Java: the same, its Decal holding
/// the object). The rule for whoever saves a document follows from it: the images to write are
/// those the components name, looked up with findDecalImage(), not getDecalList() (Java's
/// saver collects decal.getImage() from the components).
///
/// Imported decal images: components carried here from another document (ComponentCopy) bring
/// the images they show with them, and importDecalImage() puts each into the registry
/// (DecalRegistry::importImage(): an image the document has, registered again when it was
/// removed, or a copy, renamed when its name is taken), right before the components go in. The
/// images it registers belong to the change that follows, the insertion of the components, and
/// undo and redo treat them so: every state of the undo history records which of them were
/// registered when it was made, and loading a state (undo(), redo()) registers them again or
/// takes them out of the list, as removeDecal() takes an image out (the image stays, its name
/// taken and findDecalImage() finding it, for the redo that brings the components back). So an
/// undo of a paste leaves getDecalList() as it was before the paste. An imported image stops
/// following the history, and is from then on left alone by undo and redo like every other
/// image (as in Java), once removeDecal() takes it out or getDecalImage() hands it out: the
/// user then has chosen it, or chosen to remove it, outside the change that brought it.
///
/// Deviations from OpenRocket:
/// - Simulations are heard while they are in the list (see above). Java's Simulation registers
///   its document as a listener when it is constructed and never removes it, so there a
///   simulation that was not added yet, or was removed, still marks the document unsaved, and
///   one made without a document and added later is never heard.
/// - getSimulationIndex() and removeSimulation(Simulation&) find the simulation by identity.
///   Java searches with equals(), which finds the first simulation that equals the argument:
///   asked to remove a copy of a simulation it would remove the original.
/// - Indices are std::size_t and getSimulationIndex() gives nullopt for Java's -1. An index out
///   of range and a null simulation are BugErrors (Java: IndexOutOfBoundsException,
///   NullPointerException).
/// - The undo errors are a signal emitted every time (see above); Java tells the user the first
///   one of a run only. startUndo() while a description is stored therefore reports two errors,
///   its own and that of the addUndoPosition() it calls; Java logs both.
/// - A description is a std::optional<std::string>, nullopt for Java's null.
/// - The document materials are in a MaterialStorage of the document (getDocumentMaterials()),
///   where Java keeps them in the three databases of its DocumentPreferences; the string list
///   of QtRocket's DocumentPreferences is not used.
/// - Texture changes: Java's components subscribe to the image in setAppearance() and
///   setInsideAppearance() and never unsubscribe, so a component fires once for every such call
///   it ever had, also for an image it no longer uses or that the document removed, and a
///   component that undo or redo made does not fire at all. Here the components that use the
///   image when it changes fire, in tree order, for the images registered in the document
///   (getDecalImage(), makeUniqueDecal()) until removeDecal() takes them out.
/// - importDecalImage() and the imported images' part in the undo history are additions (see
///   "Imported decal images"). Java pastes the other document's image objects into the rocket
///   and registers nothing: the pasted images are missing from getDecalList() and from the
///   appearance editor, and an image of the same name the document has already is saved in
///   their place (DecalRegistry, deviations).
/// - countDecalUsage(), makeUniqueDecal() and removeDecal() compare the name of the image with
///   the name a decal holds (Java compares the image objects; names are unique in a registry).
///   findDecalImage() is an addition, for whoever has a Decal and needs its image.
/// - A removed image keeps its name (see "Decal images"). In Java the name is free again, and
///   an attachment of that name, or the same file, registered after an undo of the removal
///   gives a second image object of the same name beside the one the components hold again
///   (countDecalUsage() of the new one is 0 there). Here getDecalImage() registers the removed
///   image again for the same source, another file of the same file name gets a numbered name,
///   and makeUniqueDecal() of a removed image that two components use again makes a copy under
///   a new name where Java hands the image itself back. A removed image is not heard for
///   texture changes until it is registered again.
/// - undo() and redo() from a slot while the document delivers an event of the rocket or loads
///   a state are a BugError (see what a slot must not do, above); Java lets a listener do it.
/// - The file is kept as the File Java makes of its text (setFile()): std::filesystem::path
///   keeps a separator at the end and doubled separators, which Java's File drops.
/// - getNextSimulationName() reads ASCII digits only. Java's Integer.parseInt also takes the
///   decimal digits of other scripts, so a simulation named "Simulation " and such digits counts
///   there and not here.
/// - makeUniqueDecal(null) is a BugError (Java: null comes back unless a component has a decal,
///   and then a NullPointerException).
/// - getFlightDataTypes() returns a vector without repeats, in Java's order (Java: a
///   LinkedHashSet); "the same type" is FlightDataType::equals(), as there.
/// - getUndoDetail() is an addition (Java's undo fields are private; its log prints them).
/// - getPhotoSettings() hands out the document's own map, as Java does; the photo settings are
///   kept sorted by key (Java: a HashMap). getCustomExpressions() hands out the list for reading
///   only, where Java hands out the list itself, which its expressions dialog changes behind the
///   document's back (OpenRocket bug 151): the user's edits go through setCustomExpressions(),
///   and removeCustomExpression() is one of them (Java's fires nothing).
/// - importCustomExpressions() is an addition, Java's import without its duplicates (OpenRocket
///   bug 154, its core part).
/// - getFileNoExtension() works on the UTF-8 form of the path.
/// - The constructor is public (Java: package-private, for the factory and the tests).
/// - copy() changes nothing of the document it copies (OpenRocket bug 162), and its components
///   name decal images the copy's registry does not hold (see there).
/// - Not ported: getDefaultOBJOptions() and the OBJ export options (OBJ export is not part of
///   Milestone 1); the static logger and the static application preferences, which the
///   constructor reads for those options only.
/// - Not copyable and not movable: the rocket, the simulations and the listeners point at it.
class OpenRocketDocument
{
public:
    /// The minimum number of undo levels that are stored (Java: UNDO_LEVELS).
    static constexpr std::size_t kUndoLevels = 50;
    /// The margin of the undo levels: once the number of undo levels exceeds kUndoLevels by
    /// this amount, the undo history is purged to that length (Java: UNDO_MARGIN).
    static constexpr std::size_t kUndoMargin = 10;

    /// Java: SIMULATION_NAME_PREFIX.
    static constexpr std::string_view kSimulationNamePrefix = "Simulation ";

    /// A document of @p rocket, which it takes over (see the class comment for what the
    /// constructor does to it). OpenRocketDocumentFactory makes documents.
    /// @throws BugError when @p rocket is null
    explicit OpenRocketDocument(std::unique_ptr<Rocket> rocket);

    OpenRocketDocument(const OpenRocketDocument&)            = delete;
    OpenRocketDocument& operator=(const OpenRocketDocument&) = delete;
    OpenRocketDocument(OpenRocketDocument&&)                 = delete;
    OpenRocketDocument& operator=(OpenRocketDocument&&)      = delete;
    ~OpenRocketDocument();

    // --------------------------------------------------------------- custom expressions

    /// Adds @p expression to the list, also when the list already holds an equal one (Java only
    /// logs that it does). The loader's path (DatatypeHandler), as in Java: no event, and the
    /// document stays saved. A user's edit goes through setCustomExpressions().
    void addCustomExpression(CustomExpression expression);

    /// Removes the first expression of the list that equals @p expression, if any (Java's
    /// removeCustomExpression(), and its expressions dialog's Delete, which removes the first
    /// equal expression from the list getCustomExpressions() hands it): a user's edit, made
    /// through setCustomExpressions(), so that a removal is a change of the document (one event,
    /// the document not saved) and removing an expression the list does not hold is none.
    ///
    /// OpenRocket bug 151, fixed here too: Java's removal fires nothing and leaves the document
    /// saved.
    void removeCustomExpression(const CustomExpression& expression);

    /// The one entry point for the user's edits of the custom expressions: makes @p expressions
    /// the list. Each edit of the expressions dialog is a new list: a new expression appended
    /// (Java: CustomExpression.addToDocument(), which adds nothing when the list holds an equal
    /// one), an edited copy in the place of the expression it edits, an expression deleted, one
    /// moved up or down (Java swaps it with its neighbour), the expressions of another design
    /// imported (importCustomExpressions()). When the list changes (operator== of the lists, the
    /// four texts of each expression in order), the document draws a new modification id, so
    /// that isSaved() becomes false, and then emits documentChanged() of kind DOCUMENT with the
    /// document as the source (its slots see the new list); when it does not, nothing happens.
    /// Nothing is checked: the dialog's checks (CustomExpression::checkAll()) are the caller's,
    /// as a file's expressions are not checked either. Not undoable, as in Java, whose undo
    /// history holds the rocket and the simulations alone: the history is not touched, and
    /// undo() and redo() leave the expressions as they are.
    ///
    /// OpenRocket bug 151, fixed here: Java's dialogs change the list getCustomExpressions()
    /// hands them, and its expressions, and tell nobody (CustomExpressionPanel.java:108-109, the
    /// import; :152, a deletion; :160-166, a move; ExpressionBuilderDialog.java:83-144, the
    /// builder's edits of the document's own expression; CustomExpression.java:478-494 and
    /// :500-508, its new and restored expressions): the document stays saved, and closing its
    /// window loses the change without a question.
    void setCustomExpressions(std::vector<CustomExpression> expressions);

    /// Appends each of @p expressions that the list does not hold yet (operator==), in order, so
    /// that an expression @p expressions holds twice is added once: the import of another
    /// design's expressions. Returns the number of expressions appended; when it is not 0, the
    /// list changed as through setCustomExpressions() (one event, the document not saved).
    ///
    /// OpenRocket bug 154, its core part, fixed here: Java's import (CustomExpressionPanel.java:
    /// 108-109) adds every expression of the other design through addCustomExpression(), the
    /// equal ones too, which then stand twice in the list.
    std::size_t importCustomExpressions(std::span<const CustomExpression> expressions);

    /// The custom expressions, in order. For reading only (Java hands out the list itself): the
    /// user's edits go through setCustomExpressions() (OpenRocket bug 151).
    [[nodiscard]] const std::vector<CustomExpression>& getCustomExpressions() const noexcept
    {
        return m_customExpressions;
    }

    /// All the flight data types defined or available in any way in the document: the built-in
    /// ones (FlightDataType::allTypes()), then the type of every custom expression
    /// (CustomExpression::getType(), which registers it), then the types of every extension of
    /// every simulation, in that order; a type equal to an earlier one
    /// (FlightDataType::equals(): the same name, ignoring case) is left out.
    /// @throws BugError when a simulation holds a null extension
    [[nodiscard]] std::vector<const FlightDataType*> getFlightDataTypes() const;

    // ---------------------------------------------------------------------- the rocket

    /// The rocket of the document.
    [[nodiscard]] Rocket&       getRocket() noexcept { return *m_rocket; }
    [[nodiscard]] const Rocket& getRocket() const noexcept { return *m_rocket; }

    /// The selected configuration of the rocket.
    [[nodiscard]] FlightConfiguration&       getSelectedConfiguration();
    [[nodiscard]] const FlightConfiguration& getSelectedConfiguration() const;

    /// Gives every flight configuration that has no name of its own
    /// (FlightConfiguration::getStoredName() is nullopt) the default name of @p preferences
    /// (Preferences::getDefaultFlightConfigName()) as its name: the configurations of the rocket,
    /// the default one among them, and those of every state of the undo history, the redo states
    /// included. Call it for every open document right before the default name changes ("Save as
    /// default" of the rename dialog, Preferences::setDefaultFlightConfigName(); a reset of all
    /// preferences), so that the existing configurations keep the name they show and only those
    /// made afterwards take the new default, before and after an undo or a redo, as in OpenRocket.
    /// Java stores the default name in every FlightConfiguration it constructs (an undo state is
    /// a copy of the rocket, so its configurations hold the name of their time too); QtRocket's
    /// FlightConfiguration looks the default up when it is asked (see its class comment), so the
    /// names are pinned here instead (decision O-M3-7 of Milestone 3).
    ///
    /// It changes nothing a user sees and nothing else: no event is emitted, the document stays
    /// saved or unsaved and clean or dirty as it was, the undo history keeps its states and
    /// descriptions. A configuration so named is overridden once the default has changed
    /// (FlightConfiguration::isNameOverridden()), so a save writes its name, as Java's does.
    ///
    /// Deviations from OpenRocket: an empty default name cannot be stored
    /// (FlightConfiguration::setName() takes "" for the default), so with an empty default the
    /// configurations go on following the preference, where Java keeps "". The name of the error
    /// id's configuration, which no rocket holds, cannot be set either.
    void pinFlightConfigurationNames(const Preferences& preferences);

    // ------------------------------------------------------------------------ the file

    /// The file of the document, or nullopt (Java: null): where it was loaded from or saved to.
    /// A loader does not set it; its caller does.
    [[nodiscard]] const std::optional<std::filesystem::path>& getFile() const noexcept
    {
        return m_file;
    }

    /// The file without its extension (".ork" removed), or nullopt without a file. As in Java:
    /// the absolute path (absolutePath()) is cut at its last dot when what follows the dot is
    /// "ork" or "rkt", exactly; otherwise the file comes back as setFile() keeps it, not made
    /// absolute.
    /// "x.ork.gz" and "x.rkt.gz" therefore come back unchanged (their extension is "gz"; Java
    /// lists "ork.gz" and "rkt.gz", which what follows a last dot can never be), and so does
    /// "x.ORK". A separator the cut leaves at the end is dropped, as Java's File drops it.
    [[nodiscard]] std::optional<std::filesystem::path> getFileNoExtension() const;

    /// Sets the file; nullopt for none. The path is kept as Java's File keeps its text: without
    /// a separator at its end and with runs of separators as one ("/a/b.ork/" and "/a//b.ork"
    /// are the file "/a/b.ork"); "." and ".." stay, and the path is not made absolute.
    void setFile(std::optional<std::filesystem::path> file);

    /// Whether the document is as it was when it was last saved (see the class comment).
    [[nodiscard]] bool isSaved() const noexcept { return m_modId == m_savedId; }

    /// Marks the current state as the saved one, or, with false, no state.
    void setSaved(bool saved) noexcept;

    /// The default storage options of the document: the object itself, which loaders and the
    /// save dialog change.
    [[nodiscard]] StorageOptions& getDefaultStorageOptions() noexcept { return m_storageOptions; }
    [[nodiscard]] const StorageOptions& getDefaultStorageOptions() const noexcept
    {
        return m_storageOptions;
    }

    // -------------------------------------------------------------------------- decals

    /// The decal images registered in the document, sorted by name. An image that removeDecal()
    /// took out is not listed, also when an undo made a component use it again (as in Java).
    [[nodiscard]] std::vector<std::shared_ptr<DecalImage>> getDecalList() const;

    /// The number of uses of @p image in the rocket: one for every component whose appearance
    /// has a decal of the image's name, and one more when its inside appearance does.
    [[nodiscard]] int countDecalUsage(const DecalImage& image) const;

    /// Takes @p decal off every component that uses it (outside, then inside, component by
    /// component in tree order: the appearance is set again without the image, which fires the
    /// component's NONFUNCTIONAL_CHANGE) and out of the registry's list. When either did
    /// something, emits documentChanged() with the document as the source and returns true.
    /// Null gives false. As in the registry the name of the image decides, not the object. The
    /// image stays findable by its name (findDecalImage()), for the components that an undo
    /// gives it back to.
    /// @throws BugError when a slot of one of the components' events changes the component tree
    bool removeDecal(const DecalImage* decal);

    /// An image for a component that is to change its decal without changing the others':
    /// @p image itself when at most one use of it is counted, else a copy under a new name
    /// (DecalRegistry::makeUniqueImage()).
    /// @throws BugError when @p image is null
    [[nodiscard]] std::shared_ptr<DecalImage> makeUniqueDecal(
        const std::shared_ptr<DecalImage>& image);

    /// The decal image of @p attachment, registered now when it is new, or again when it is
    /// the image of that source that removeDecal() took out (DecalRegistry::getDecalImage()). A
    /// Decal is made with the name of the image, which is not always the attachment's.
    /// @throws BugError when @p attachment is null
    [[nodiscard]] std::shared_ptr<DecalImage> getDecalImage(
        const std::shared_ptr<const Attachment>& attachment);

    /// Whether getDecalImage(@p attachment) would give an image the document has already and
    /// make no new one (DecalRegistry::hasDecalImage()); and how many images are registered,
    /// which is the length of getDecalList(). Additions, for the .ork loader, which bounds the
    /// images a file may give a document (DocumentConfig::kMaxDecalImages).
    /// @throws BugError when @p attachment is null
    [[nodiscard]] bool hasDecalImage(const std::shared_ptr<const Attachment>& attachment) const;
    [[nodiscard]] std::size_t getDecalImageCount() const noexcept { return m_decalRegistry.size(); }

    /// The image named exactly @p name (Decal::getImageName()), or null (an addition: Java's
    /// Decal holds the image): a registered image, or one that removeDecal() took out of the
    /// list, whose name an undo may have put back on a component. A saver finds the images of
    /// the components with this.
    [[nodiscard]] std::shared_ptr<DecalImage> findDecalImage(std::string_view name) const;

    /// The image of this document for @p image, an image of another document that components
    /// about to come into this one show (DecalRegistry::importImage()): an image the document
    /// has, or a copy of @p image registered now under its name or, when that is taken, a
    /// unique one. The components are to name the image returned, whose name may differ from
    /// @p image's. For ComponentCopy::insertInto(), which calls it after the caller's
    /// addUndoPosition() and before it inserts the components: an image registered here
    /// follows the undo history (see "Imported decal images" in the class comment). Emits
    /// nothing; the change that follows does. An addition (Java registers nothing).
    [[nodiscard]] std::shared_ptr<DecalImage> importDecalImage(const DecalImage& image);

    /// How many images importDecalImage() of each of @p images, one after the other in their
    /// order, would register: by how much getDecalImageCount() would grow
    /// (DecalRegistry::countImports()). Changes nothing. An addition, for
    /// ComponentCopy::countNewDecalImages().
    [[nodiscard]] std::size_t countDecalImports(
        const std::vector<std::shared_ptr<const DecalImage>>& images) const;

    // --------------------------------------------------------------------- simulations

    /// The simulations of the document: a copy of the list.
    [[nodiscard]] std::vector<std::shared_ptr<Simulation>> getSimulations() const
    {
        return m_simulations;
    }

    /// The number of simulations in the document.
    [[nodiscard]] std::size_t getSimulationCount() const noexcept { return m_simulations.size(); }

    /// The simulation at @p n.
    /// @throws BugError when @p n is not below getSimulationCount()
    [[nodiscard]] std::shared_ptr<Simulation> getSimulation(std::size_t n) const;

    /// The index of @p simulation, this very object, in the list, or nullopt (Java: -1).
    [[nodiscard]] std::optional<std::size_t> getSimulationIndex(
        const Simulation& simulation) const noexcept;

    /// Adds @p simulation at the end of the list.
    /// @throws BugError when @p simulation is null
    void addSimulation(std::shared_ptr<Simulation> simulation);

    /// Inserts @p simulation at @p n (0 to getSimulationCount()); creates its flight
    /// configuration in the rocket when the rocket has none of that id; then marks the change
    /// (a new modification id, the redo states dropped, the undo step labelled,
    /// undoRedoChanged()) and emits documentChanged() of kind SIMULATION with the simulation.
    /// @throws BugError when @p simulation is null or @p n is above getSimulationCount()
    void addSimulation(std::shared_ptr<Simulation> simulation, std::size_t n);

    /// Removes @p simulation, this very object, from the list. The change is marked and the
    /// event emitted as by addSimulation(), also when the simulation was not in the list (as in
    /// Java).
    void removeSimulation(Simulation& simulation);

    /// Removes the simulation at @p n and returns it.
    /// @throws BugError when @p n is not below getSimulationCount()
    std::shared_ptr<Simulation> removeSimulation(std::size_t n);

    /// Removes every simulation of the flight configuration @p configId (each as
    /// removeSimulation() does) and then the configuration from the rocket
    /// (Rocket::removeFlightConfiguration()).
    void removeFlightConfigurationAndSimulations(const FlightConfigurationId& configId);

    /// A name for the next simulation: kSimulationNamePrefix and a number one above the largest
    /// that a simulation named "Simulation <number>" has (Integer.parseInt of what follows the
    /// prefix: "Simulation +7" and "Simulation 007" count, "Simulation 12 " does not), 1 when
    /// there is none. As in Java the number wraps around: beside "Simulation 2147483647" the
    /// answer is "Simulation -2147483648". Deviation: the digits are ASCII digits; Java also
    /// reads the decimal digits of other scripts (Arabic-Indic, fullwidth, ...).
    [[nodiscard]] std::string getNextSimulationName() const;

    // ---------------------------------------------------------------------------- undo

    /// Adds an undo point at this position. Call it before any action that is to be undoable:
    /// all actions after the call will be undone by a single undo. @p description is a short
    /// text of the actions that follow, as an edit menu shows it ("Modify body tube"); nullopt
    /// when they are not known. See the class comment.
    void addUndoPosition(std::optional<std::string> description);

    /// Starts a time-limited undoable operation: addUndoPosition(@p description), remembering
    /// the description that was in force. stopUndo() must follow before any other undo call.
    void startUndo(std::optional<std::string> description);

    /// Ends the operation startUndo() began: addUndoPosition() with the description that was in
    /// force before it.
    void stopUndo();

    /// Clears the undo history: the current state becomes its only state. Emits
    /// undoRedoChanged(). The description for the next change stays.
    void clearUndo();

    /// Whether undo() can be performed: the position is not the first state, or the document is
    /// dirty.
    [[nodiscard]] bool isUndoAvailable() const;

    /// The description of what undo() would undo; nullopt when undo is not available or the
    /// step has no description.
    [[nodiscard]] std::optional<std::string> getUndoDescription() const;

    /// Whether redo() can be performed: there are states after the position.
    [[nodiscard]] bool isRedoAvailable() const noexcept;

    /// The description of what redo() would redo; nullopt when redo is not available or the
    /// step has no description.
    [[nodiscard]] std::optional<std::string> getRedoDescription() const;

    /// Performs an undo: in the clean state the position moves back one state, in the dirty
    /// state the current state is appended first (so that redo can come back to it) and the
    /// position stays; the state at the position is then loaded. When undo is not available an
    /// undo error is reported, undoRedoChanged() is emitted and nothing else happens. Whatever
    /// the loading does (Java: finally), undoRedoChanged() is emitted at the end.
    /// @throws BugError when a slot calls it while the document delivers an event of the rocket
    ///         or loads a state (see the class comment); nothing is changed then
    void undo();

    /// Performs a redo: the position moves forward one state, which is loaded. Otherwise as
    /// undo().
    void redo();

    /// The state of the undo mechanism, for diagnostics and tests (an addition: Java's fields
    /// are private, and its log prints them with every undo call).
    struct UndoDetail
    {
        /// The position in the history.
        std::size_t position{0};
        /// The description of every state of the history, in order; their number is the size
        /// of the history.
        std::vector<std::optional<std::string>> descriptions;
        /// The description the next change gets.
        std::optional<std::string> nextDescription;
        /// The description stopUndo() puts back.
        std::optional<std::string> storedDescription;
        /// Whether the document is in the clean state.
        bool clean{true};
    };
    [[nodiscard]] UndoDetail getUndoDetail() const;

    // ------------------------------------------------------------------------- signals

    /// Emitted when what undo and redo would do may have changed.
    [[nodiscard]] Signal<>& undoRedoChanged() noexcept { return m_undoRedoChanged; }

    /// Emitted when something in the document changed (see the class comment).
    [[nodiscard]] Signal<const DocumentChangeEvent&>& documentChanged() noexcept
    {
        return m_documentChanged;
    }

    /// Emitted by fireDocumentSavingEvent(): the document is about to be saved.
    [[nodiscard]] Signal<const DocumentChangeEvent&>& documentSaving() noexcept
    {
        return m_documentSaving;
    }

    /// Emitted with "Undo/Redo error: <error>" for every undo error (see the class comment).
    [[nodiscard]] Signal<const std::string&>& undoErrorOccurred() noexcept
    {
        return m_undoErrorOccurred;
    }

    /// Emits documentChanged() with @p event. It changes nothing else: neither the saved state
    /// nor the undo history.
    void fireDocumentChangeEvent(const DocumentChangeEvent& event) const;

    /// Emits documentSaving() with @p event.
    void fireDocumentSavingEvent(const DocumentChangeEvent& event) const;

    // -------------------------------------------------------------------------- others

    /// ">> Dumping simulation list:" and one line per simulation, "    [index] name (the short
    /// key of its configuration id) ", each line ended by a newline.
    [[nodiscard]] std::string toSimulationDetail() const;

    /// The settings of the photo studio, as the keys and texts a file holds them: the map
    /// itself. The core does not interpret them; they are kept so that a file is saved with the
    /// settings it was loaded with.
    [[nodiscard]] std::map<std::string, std::string>& getPhotoSettings() noexcept
    {
        return m_photoSettings;
    }
    [[nodiscard]] const std::map<std::string, std::string>& getPhotoSettings() const noexcept
    {
        return m_photoSettings;
    }
    void setPhotoSettings(std::map<std::string, std::string> photoSettings);

    /// The preferences saved with the document. A change of one makes the document unsaved and
    /// emits documentChanged() with the preferences as the source.
    [[nodiscard]] DocumentPreferences& getDocumentPreferences() noexcept { return m_docPrefs; }
    [[nodiscard]] const DocumentPreferences& getDocumentPreferences() const noexcept
    {
        return m_docPrefs;
    }

    /// The materials of the document (see the class comment; Java: the material databases of
    /// getDocumentPreferences()). A loader adds the materials a file lists, a saver writes
    /// allMaterials().
    [[nodiscard]] MaterialStorage& getDocumentMaterials() noexcept { return m_documentMaterials; }
    [[nodiscard]] const MaterialStorage& getDocumentMaterials() const noexcept
    {
        return m_documentMaterials;
    }

    /// Adds to the document materials every material of the rocket's components
    /// (RocketComponent::getAllMaterials()) that is user-defined and a document material. For a
    /// rocket that got such materials before it belonged to the document.
    void reloadDocumentMaterials();

    /// Gives every component that holds a material equal to @p old (Material::operator==) the
    /// values of @p replacement instead (RocketComponent::replaceMaterial(), with the flags of
    /// @p replacement): first the components of the rocket, then those of the rocket of every
    /// state of the undo history, the redo states included, each written directly, without an
    /// event, a new modification id or clearPreset(). Then, when a component of the rocket held
    /// it, the rocket fires one MASS_CHANGE (Java's fireChange() of the Materials page), which
    /// makes the document unsaved and dirty and drops the redo states as every change of the
    /// rocket does. Returns whether a component of the rocket held it.
    ///
    /// It is what OpenRocket's Materials page does when the user edits a document material
    /// (MaterialEditPanel.java:248-256): Java loads the new values into the material object
    /// itself, which the components holding it and the undo history's copies of them share, so
    /// the edit reaches the design and every state an undo or redo brings back, and is not
    /// undoable itself. Materials are values here (see Material), so the replacement goes by
    /// equality: also every component of a design loaded from a file is reached, where Java's
    /// loader gives each component its own instance and the edit changes one of them (OpenRocket
    /// bug 73), and a component that holds an equal material that is not the document's (a
    /// built-in one of the same values) is reached too.
    ///
    /// Left alone: the simulations and their stored results, the document's own material lists
    /// (getDocumentMaterials()), which the caller updates as Java's page does (it removes the old
    /// material before and adds the edited one after), and everything outside the document.
    ///
    /// @p old and @p replacement may be materials of the rocket's components (a material getter
    /// returns a reference to its slot, as in replaceMaterial(nose.getMaterial(), edited)): both
    /// are copied before anything is written, so every component and undo state that held the
    /// old material is reached. A material of a storage (MaterialDatabase::get() of a database of
    /// getDocumentMaterials() or of the application's MaterialStorage) is a reference into it
    /// that the storage's removeMaterial() or addMaterial() invalidates: in Java's order (the old
    /// material removed first) the caller copies it before the removal and passes the copy.
    ///
    /// Deviations from Java: a clipboard's copies of components keep the old material (Java's
    /// copies share the edited instance); and the event is fired only when the rocket changed:
    /// Java's page fires it after every action (OpenRocket bug 85, which the page fixes), and
    /// one fired for a material that only states of the history hold would drop the very redo
    /// states that were just rewritten and mark an unchanged design unsaved.
    /// @throws BugError when @p old and @p replacement differ in type (Java's loadFrom():
    ///         IllegalArgumentException); nothing is changed then
    bool replaceMaterial(const Material& old, const Material& replacement);

    /// A copy of this document, for the optimizer, its only user (Java: copy(), "used from the
    /// Optimization routine to store alternatives of the same rocket"; the optimization dialog's
    /// working copy, made again by its Reset). As Java builds it:
    /// - a new document (OpenRocketDocumentFactory::createDocumentFromRocket()) of a copy of the
    ///   rocket with the original ids (Rocket::copyRocketWithOriginalId(): the same component ids,
    ///   the same flight configurations, the same selected configuration), which belongs to the
    ///   copy (Rocket::getDocument());
    /// - for each simulation, in order, Simulation::duplicateSimulation() of the copy's rocket (the
    ///   name, the configuration id, the conditions, the landing dispersion settings, clones of the
    ///   extensions, copies of the plot appearances; not simulated) added to the copy with
    ///   addSimulation(). So the copy hears its simulations (see the class comment), and holding
    ///   one it is not saved and its undo history is dirty (isUndoAvailable(): the state the
    ///   constructor made has no simulation), as Java's copy is.
    /// Nothing else is copied, as in Java: the copy has no file, its storage options, document
    /// preferences and photo settings are new ones, its document materials and decal images none,
    /// and it has no custom expressions (Java's copy() copies none either, so a copy's
    /// getFlightDataTypes() lacks theirs). An edit of either document, its rocket or a simulation,
    /// leaves the other as it is.
    ///
    /// The duplicates' getDocument() stays this document, as in Java's duplicateSimulation()
    /// (also for a copy of a copy: the simulations of both name the first document). A Simulation
    /// only remembers it (see there), and the copy refers to this document nowhere else, so the
    /// copy may outlive it; whoever reads getDocument() of a copy's simulation must know that the
    /// document it names is alive. The duplicates share the simulations' preference store
    /// (Simulation::getPreferences()), which must outlive the copy. copy() reads the rocket and
    /// the simulations: it belongs to the thread that owns this document, and so does the copy.
    ///
    /// OpenRocket bug 162, fixed here (its first half; the second is RocketOptimizationFunction's,
    /// whose evaluation copies have no document): Java's duplicates keep the copied document as
    /// their change listener (Simulation.java:185-197, :813-818), so copy() itself tells it of a
    /// change for every simulation whose conditions are not the default ones (the duplicate's
    /// copyConditionsFrom(): up to three events each) and makes it unsaved, and every later
    /// change of a copy's simulation, the optimizer's own and those of its worker thread, reaches
    /// it: an opened optimization dialog marks the user's design modified. Here a document hears
    /// only the simulations of its own list: copy() emits nothing in this document and leaves its
    /// saved state, its modification id and its undo history as they were, and so does every
    /// change of the copy and its simulations.
    ///
    /// Deviation from OpenRocket: the copy's components name the decal images of this document
    /// (Decal::getImageName()), which the copy's registry does not hold, so the copy's
    /// findDecalImage() finds none of them; Java's copy lists no image either
    /// (getDecalList()), but its components hold the image objects themselves. Nothing that works
    /// on a copy (the optimizer's evaluations and its 2D figure) reads an image.
    [[nodiscard]] std::unique_ptr<OpenRocketDocument> copy() const;

    // HOOK(obj-export): Java's getDefaultOBJOptions() comes with the OBJ export.

private:
    /// A state of the undo history (defined with the implementation).
    struct UndoState;

    /// Java's componentChanged() followed by stateChanged(): the rocket's change listener.
    void rocketChanged(const ComponentChangeEvent& event);

    /// Java's stateChanged() for a simulation of the list.
    void simulationChanged(Simulation& simulation);

    /// Java's stateChanged() for the document preferences.
    void preferencesChanged();

    /// Java's simulationsChanged(): the list of simulations changed.
    void simulationsChanged();

    /// Takes the simulation at @p n, which must be in range, out of the list and stops listening
    /// to it.
    std::shared_ptr<Simulation> removeAt(std::size_t n);

    /// Connects to @p simulation's changed(), unless the document listens to it already (a
    /// simulation that is in the list twice).
    void listenTo(Simulation& simulation);

    /// Disconnects from @p simulation's changed() when it is no longer in the list.
    void stopListeningTo(const Simulation& simulation);

    /// Connects to the changed() of @p image when it is registered in the document and not
    /// heard yet. Null does nothing.
    void watchDecalImage(const std::shared_ptr<DecalImage>& image);

    /// The slot of the decal image named @p name: fires TEXTURE_CHANGE on the components that
    /// use it.
    void decalImageChanged(std::string_view name);

    /// Takes the image named @p name off every component; true when a component used it.
    bool clearDecalUsage(std::string_view name);

    /// The names of the imported images (m_importedDecals) that are registered now.
    [[nodiscard]] std::set<std::string, std::less<>> registeredImportedDecals() const;

    /// Registers every imported image whose name is in @p registered and is not registered,
    /// and takes every other registered one out of the list (see "Imported decal images").
    void restoreImportedDecals(const std::set<std::string, std::less<>>& registered);

    // Java's private helpers of the undo mechanism, under their names.
    void               checkDescription(const std::optional<std::string>& description);
    [[nodiscard]] bool isCheckNoModification(const std::optional<std::string>& description);
    void               checkUndoPositionConsistency();
    void               addStateToUndoHistory(std::optional<std::string> description);
    void               maintainMaximumUndoSize();
    void               setLatestDescription();
    void               removeRedoInfo();
    [[nodiscard]] bool isCleanState() const;
    [[nodiscard]] std::vector<std::unique_ptr<Simulation>> copySimulationsForUndo() const;
    void loadSimulationsFrom(const std::vector<std::unique_ptr<Simulation>>& simulationsSnapshot);
    void logUndoError(std::string_view error) const;
    void fireUndoRedoChangeEvent() const;

    /// The current state, as a new entry of the history without a description.
    [[nodiscard]] std::shared_ptr<UndoState> currentState() const;

    /// Whether the simulations equal @p snapshot: the same number, pairwise equal (Java:
    /// simulations.equals(snapshot)).
    [[nodiscard]] bool simulationsEqual(
        const std::vector<std::unique_ptr<Simulation>>& snapshot) const;

    /// What undo() and redo() share: loads the state at the position into the rocket and the
    /// simulations with the in-undo flag set, checking the component structure before and after
    /// the rocket is loaded when @p checkStructure (undo does, redo does not); whatever
    /// happens, the flag is put back and undoRedoChanged() emitted (Java: the finally block).
    void loadStateAtPosition(bool checkStructure);

    /// The state of the history at the position, shared with the history.
    /// @throws BugError when the position is beyond the history (Java:
    ///         IndexOutOfBoundsException)
    [[nodiscard]] std::shared_ptr<UndoState> stateAtPosition() const;

    /// Throws a BugError naming @p call when the document is busy (see m_busyDepth).
    void refuseWhileBusy(std::string_view call) const;

    /// The rocket; declared first, so that it is destroyed last: the simulations and the undo
    /// states refer to it.
    std::unique_ptr<Rocket> m_rocket;

    DocumentPreferences m_docPrefs;
    /// The document materials (Java: the three material databases of docPrefs).
    MaterialStorage m_documentMaterials;

    std::vector<std::shared_ptr<Simulation>> m_simulations;
    std::vector<CustomExpression>            m_customExpressions;

    /// The photo settings, as a map of keys with their content.
    std::map<std::string, std::string> m_photoSettings;

    /// The undo history. Whenever a new undo position is created while the document is in the
    /// dirty state, the current state is copied here. The states are shared so that the one
    /// being loaded survives a slot that changes the history.
    std::vector<std::shared_ptr<UndoState>> m_undoHistory;
    bool                                    m_inUndoRedo{false};

    /// Above zero while the document delivers an event of the rocket, loads a state or walks
    /// the components for a decal: undo() and redo() are refused then (see the class comment).
    int m_busyDepth{0};

    /// The position in the undo history we are currently at. If modifications have been made,
    /// the document is in the dirty state and this points to the previous clean state.
    std::size_t m_undoPosition{0};

    /// The description of the next action that modifies this document.
    std::optional<std::string> m_nextDescription;
    std::optional<std::string> m_storedDescription;

    std::optional<std::filesystem::path> m_file;
    ModId                                m_modId{ModId::invalid()};
    ModId                                m_savedId{ModId::invalid()};

    StorageOptions m_storageOptions;

    DecalRegistry m_decalRegistry;
    /// The names of the images importDecalImage() registered that follow the undo history
    /// (see "Imported decal images" in the class comment).
    std::set<std::string, std::less<>> m_importedDecals;

    Signal<>                           m_undoRedoChanged;
    Signal<const DocumentChangeEvent&> m_documentChanged;
    Signal<const DocumentChangeEvent&> m_documentSaving;
    Signal<const std::string&>         m_undoErrorOccurred;

    // The document's connections; declared last, so that they are cut first.
    ComponentChangeSignal::ScopedConnection   m_rocketConnection;
    Signal<const Material&>::ScopedConnection m_materialConnection;
    Signal<>::ScopedConnection                m_preferencesConnection;
    /// One connection per simulation of the list.
    std::map<const Simulation*, Signal<>::ScopedConnection> m_simulationConnections;
    /// One connection per registered decal image, by its name.
    std::map<std::string, Signal<>::ScopedConnection, std::less<>> m_decalConnections;
};

}  // namespace QtRocket

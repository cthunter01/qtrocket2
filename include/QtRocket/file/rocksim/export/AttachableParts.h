#pragma once

#include <memory>
#include <vector>

namespace QtRocket
{

class BasePartDto;

/// What a data transfer object of the RockSim export that has the element <AttachedParts> can do
/// (OpenRocket's file/rocksim/export/AttachableParts): take a part into that element. RockSim
/// keeps the parts attached to a part in a container element of their own,
///
///     <AttachedParts></AttachedParts>
///
/// and the classes that write one implement this interface (the nose cones and transitions, the
/// body tubes and the inner tubes, and the pods and parallel stages).
///
/// Differences from Java:
/// - A part is handed over (std::unique_ptr): the container owns its parts, in the order they
///   were added, which is the order they are written in.
/// - getAttachedParts() is part of the interface (Java: a bean getter of BodyTubeDTO alone,
///   BodyTubeDTO.java:233-235): RockSimSaver walks the parts of every container to count what
///   QtRocket's loader would make of the file.
/// - Java's addAttachedPart() ignores a part the container already holds (its contains() guard),
///   and removeAttachedPart() takes one out again. Both exist for the constructors that add
///   themselves or their siblings to the container of their parent (a tube coupler, the members
///   of a cluster). A part that was handed over cannot be handed over twice, so the guard goes:
///   a tube coupler is attached once, by TubeCouplerDto::attachTo(). And removeAttachedPart() is
///   not ported: its one call (InnerBodyTubeDTO.java:76) removes the part of a cluster, which no
///   caller has attached, and here that part is never handed over (InnerBodyTubeDto::attachTo()).
class AttachableParts
{
public:
    AttachableParts(const AttachableParts&)            = delete;
    AttachableParts(AttachableParts&&)                 = delete;
    AttachableParts& operator=(const AttachableParts&) = delete;
    AttachableParts& operator=(AttachableParts&&)      = delete;
    virtual ~AttachableParts()                         = default;

    /// Attaches (associates) @p part with this component: it is written last in the element
    /// <AttachedParts>.
    virtual void addAttachedPart(std::unique_ptr<BasePartDto> part) = 0;

    /// The parts attached so far, in the order they are written in.
    [[nodiscard]] virtual const std::vector<std::unique_ptr<BasePartDto>>& getAttachedParts()
        const noexcept = 0;

protected:
    AttachableParts() = default;
};

}  // namespace QtRocket

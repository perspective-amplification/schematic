#ifndef TST_DOCUMENT_H
#define TST_DOCUMENT_H

#include <QObject>

class TstDocument : public QObject
{
    Q_OBJECT

private slots:
    void notesV9RoundTripAndLegacy();
    void notesClipboardAndTransforms();
    void notesRejectInvalidEditsAtomically();
    void deletionPreservesSharedAndSeparateTerminalIdentities();
    void deletionFailureIsAtomic();
    void freeEndCompletionIsAtomicAndRoundTrips();
    void placementConnectsWireInteriorsAndPreservesNets();
    void placementConnectsCornersAndMultipleTerminals();
    void placementReusesJunctionIdentity();
    void placementLeavesAmbiguousAndOccupiedSitesUnconnected();
    void placementFailureIsAtomic();
    void segmentMovementPreservesEndpointsAndTopology();
    void segmentMovementRejectsInvalidCandidates();
    void canvasFlipsPreserveAxesAndCommitAtomically();
    // Explicit endpoint identity must join terminals while coordinate
    // crossings without shared identities remain electrically separate.
    void connectivityUsesEndpointIdentity();

    // Moving a component must preserve an orthogonal route, its opposite
    // endpoint, and the electrical net represented by its identities.
    void movementPreservesOrthogonalRoutesAndNets();

    // A move that would collapse a direct route must be rejected atomically
    // so a connection cannot disappear or become zero length.
    void coincidentDirectEndpointsRejectMove();

    // Redundant vertices should collapse when an endpoint moves onto a
    // corner, while leaving a valid route to the next distinct point.
    void movementCollapsesRedundantCorner();

    // Removing a component preserves route legs and their branch identity.
    void componentDeletionPreservesBranches();

    // Branching must split a route at an existing corner or segment point
    // and explicitly share one newly allocated node identity.
    void branchingSplitsRoutesAtInteriorPoints();

    // Invalid route geometry and unresolved endpoints must be rejected
    // without changing document contents.
    void invalidRoutesAreRejectedAtomically();

    // A grid increment is a positive finite world-unit value and invalid
    // edits must not replace the last valid setting.
    void gridSpacingMustBePositiveAndFinite();

    // Completing a wire that branches off an existing route must apply the
    // branch split and append the new wire as one atomic change.
    void addWireBranchingAppliesSplitsAtomically();

    // Branching twice from the same wire in one call is rejected (a current
    // scope limit), and any other failure must leave wires, nodes, and ID
    // allocation completely unchanged - no orphaned split, no consumed id.
    void addWireBranchingFailureLeavesDocumentUnchanged();

    // setComponentLabels() trims both fields before validation/storage, so
    // "R1" and " R1 " are the same reference and an all-whitespace
    // reference is treated as empty.
    void setComponentLabelsTrimsBeforeValidationAndStorage();

    // An empty (or all-whitespace) reference is rejected without changing
    // the component's existing labels.
    void setComponentLabelsRejectsEmptyReference();

    // A reference that collides with another component's (trimmed)
    // reference is rejected, but renaming a component to its own current
    // reference succeeds.
    void setComponentLabelsRejectsDuplicateReferenceButAllowsSelfRename();

    // Editing only the value (same reference) succeeds and leaves the
    // reference untouched.
    void setComponentLabelsValueOnlyEditSucceeds();

    // The shared validator rejects a collinear route that reverses direction
    // (horizontal or vertical, at any bend) but still accepts a collinear
    // route that keeps going the same way.
    void routeValidationRejectsCollinearBacktracking();

    // Endpoint movement uses the same validator: a move that would leave a
    // reversing route is rejected and leaves the component and route intact.
    void movementRejectsCollinearReversal();

    // A branching wire whose completed route reverses is rejected without
    // splitting the wire, adding a node, or consuming IDs.
    void addWireBranchingRejectsReversalWithoutSideEffects();
    // rotateComponent()/setComponentMirrored() update attached routes and are
    // transactional: a transform that would break a route is rejected with
    // the component and route unchanged.
    void rotateAndMirrorUpdateRoutesTransactionally();

    // New components get the smallest unused "<prefix><n>" reference,
    // reusing numbers freed by renaming.
    void defaultReferencesUseSmallestUnusedPrefixNumber();

    // An id that is not in the symbol library cannot be placed, and the
    // failed attempt does not consume a component id.
    void addComponentRejectsUnknownSymbolWithoutConsumingId();

    // Connection tidy-up after editor edits (see DECISIONS.md).
    // Deleting a branch leaves one straight wire, not two legs at a node.
    void deletingBranchMergesInlineWires();
    // Continuing a wire from its free end extends that wire.
    void drawingFromFreeEndExtendsWire();
    // Two legs leaving one terminal along the same stretch get a shared
    // trunk, with the junction dot where they separate.
    void sharedStretchIsSplitOutAtDivergence();
    // A route that doubles back over its own free end collapses.
    void retracedFreeEndCollapses();
    // A moved or pasted terminal that lands on a wire joins it; a crossing
    // stays unconnected.
    void movedAndPastedTerminalsJoinTouchedWires();
};

#endif // TST_DOCUMENT_H

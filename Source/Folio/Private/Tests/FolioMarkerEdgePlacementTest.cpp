#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioMarkerPlacement.h"

/**
 * A marker clamped to the screen edge keeps all of itself inside the view, not only its anchor point.
 * Pinning the anchor alone left a chat bubble beside the edge hanging half off it, and a view whose
 * origin is not the viewport's (one half of a split screen) has to be respected on every side.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioMarkerEdgePlacementTest, "Folio.Marker.EdgePlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioMarkerEdgePlacementTest::RunTest(const FString& Parameters)
{
	// A view that does not start at the viewport's origin, and a 280x110 bubble anchored bottom centre.
	const FBox2D View(FVector2D(100, 60), FVector2D(900, 660));
	const FBox2D Bounds = Folio::MarkerAnchorBounds(View, FVector2D(280, 110), FVector2D(0.5, 1.0), 10.0);
	const FVector2D Centre = View.GetCenter();

	TestTrue(TEXT("A bubble that straddles the right edge is fully inset"),
		Folio::ClampMarkerToEdge(FVector2D(860, 360), Centre, Bounds).Equals(FVector2D(750, 360)));
	TestTrue(TEXT("An off-screen speaker to the left stays on the left"),
		Folio::ClampMarkerToEdge(FVector2D(0, 360), Centre, Bounds).Equals(FVector2D(250, 360)));
	TestTrue(TEXT("The top edge leaves room for a bottom-anchored bubble"),
		Folio::ClampMarkerToEdge(FVector2D(500, -200), Centre, Bounds).Equals(FVector2D(500, 180)));
	TestTrue(TEXT("A rear projection on the centre still reaches an edge"),
		Folio::ClampMarkerToEdge(Centre, Centre, Bounds).Equals(FVector2D(500, 180)));

	// Wider than the view: the margin gives way, and the bounds collapse to a line, not an inverted box.
	const FBox2D Wide = Folio::MarkerAnchorBounds(View, FVector2D(900, 110), FVector2D(0.5, 1.0), 10.0);
	TestEqual(TEXT("A marker wider than the view has one place on that axis"), Wide.Min.X, Wide.Max.X);
	return true;
}

#endif

#pragma once

#include "CoreMinimal.h"

/** The screen-edge geometry of a marker, in dp. Apart from the component so a test can reach it. */
namespace Folio
{
	/**
	 * Where a marker's anchor point may sit so the whole marker stays inside View, Margin dp in from its
	 * edges. The margin shrinks on an axis the marker barely fits, so a wide marker still fits.
	 */
	FBox2D MarkerAnchorBounds(const FBox2D& View, const FVector2D& Size, const FVector2D& Anchor, double Margin);

	/**
	 * Point moved onto the edge of Bounds along the line from the view's centre, so a marker pinned to the
	 * edge still points at what it labels. A centre outside Bounds (a marker larger than the view) uses
	 * Bounds' own centre instead.
	 */
	FVector2D ClampMarkerToEdge(const FVector2D& Point, const FVector2D& ViewCentre, const FBox2D& Bounds);
}

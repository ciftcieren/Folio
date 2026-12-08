#pragma once

#include "CoreMinimal.h"
#include "FolioMarkerDocument.h"
#include "Widgets/SLeafWidget.h"

class UGameViewportClient;
class UWorld;

/**
 * One widget over a game viewport that paints every marker in the world that viewport shows.
 *
 * One widget rather than one per marker, because a marker is not a Slate participant: it takes no
 * input, has no layout, and its position comes from a projection rather than from a slot. A hundred
 * nameplates are a hundred draw calls either way, and this way they are not a hundred widgets Slate
 * has to arrange, hit test and invalidate.
 *
 * It sits under everything a game adds to the viewport itself, so a HUD, a menu or a loading screen
 * covers markers rather than fighting them.
 */
class SFolioMarkerLayer : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFolioMarkerLayer) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetViewport(UGameViewportClient* InViewport) { Viewport = InViewport; }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

private:
	/** folio.Paint.SingleElement: every marker in one Slate element. False leaves the frame to the per-draw path. */
	bool PaintSingleElement(TConstArrayView<const UFolioMarkerDocument::FPlacement*> Visible, const FGeometry& AllottedGeometry,
		const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, bool bReplay) const;

	/** The world is read from it at paint time, so a seamless travel keeps the layer and its markers. */
	TWeakObjectPtr<UGameViewportClient> Viewport;
};

/** Owns the one layer per game viewport, and puts it there the first time a marker needs it. */
class FFolioMarkerLayer
{
public:
	/** Adds the layer to the world's viewport if it is not already there. Cheap to call repeatedly. */
	static void EnsureAttached(const UWorld* World);

	/** Takes them all down. Called when the module shuts down; a viewport closing does it for us. */
	static void DetachAll();

private:
	/**
	 * One layer per viewport. Several play-in-editor clients run in one process, each with its own
	 * viewport, and a single shared layer moved to whichever world asked last: every other client
	 * lost its markers. Weak both ways, because the viewport owns the widget and travel clears it.
	 */
	static TMap<TWeakObjectPtr<UGameViewportClient>, TWeakPtr<SFolioMarkerLayer>> Layers;
};

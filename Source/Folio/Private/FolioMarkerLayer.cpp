#include "FolioMarkerLayer.h"

#include "FolioDocumentHost.h"
#include "FolioMarkerDocument.h"
#include "FolioModule.h"
#include "FolioRenderInterface.h"
#include "FolioSettings.h"
#include "FolioThreading.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"

#include <RmlUi/Core/Context.h>

TMap<TWeakObjectPtr<UGameViewportClient>, TWeakPtr<SFolioMarkerLayer>> FFolioMarkerLayer::Layers;

void SFolioMarkerLayer::Construct(const FArguments&)
{
	// Nothing here takes input: a marker is a label on the world, and letting one swallow a click
	// under the cursor would be a bug that only appears when a nameplate happens to be in the way.
	SetVisibility(EVisibility::HitTestInvisible);
	SetCanTick(false);
}

int32 SFolioMarkerLayer::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
	const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, const int32 LayerId,
	const FWidgetStyle& InWidgetStyle, const bool bParentEnabled) const
{
	FOLIO_RML_SCOPE();

	const UGameViewportClient* PaintingViewport = Viewport.Get();
	const UWorld* Painting = PaintingViewport ? PaintingViewport->GetWorld() : nullptr;
	if (!Painting)
	{
		return LayerId;
	}

	FFolioRenderInterface* Renderer = FFolioModule::Get().GetRenderInterface();
	if (!Renderer)
	{
		return LayerId;
	}

	// Gathered rather than painted straight from the live list, because the paint order is the sort
	// order and registration order is arbitrary.
	TArray<const UFolioMarkerDocument::FPlacement*> Visible;
	Visible.Reserve(UFolioMarkerDocument::GetLive().Num());

	for (const UFolioMarkerDocument* Marker : UFolioMarkerDocument::GetLive())
	{
		if (!Marker || Marker->GetWorld() != Painting)
		{
			continue;
		}

		if (const UFolioMarkerDocument::FPlacement* Placement = Marker->GetPlacement())
		{
			if (Placement->Host && Placement->Host->GetContext())
			{
				Visible.Add(Placement);
			}
		}
	}

	Visible.StableSort([](const UFolioMarkerDocument::FPlacement& A, const UFolioMarkerDocument::FPlacement& B)
	{
		return A.SortOrder < B.SortOrder;
	});

	int32 Highest = LayerId;

	for (const UFolioMarkerDocument::FPlacement* Placement : Visible)
	{
		// The document is laid out at its authored size and placed by a transform, rather than laid
		// out at its scaled size. A scaled layout would reflow the text at every distance, so a
		// nameplate would rewrap as the player walked towards it.
		const FGeometry Marker = AllottedGeometry.MakeChild(
			FVector2f(Placement->Size),
			FSlateLayoutTransform(Placement->Scale, FVector2f(Placement->Position)));

		const FIntPoint ContextSize(
			FMath::Max(1, FMath::RoundToInt(Placement->Size.X)),
			FMath::Max(1, FMath::RoundToInt(Placement->Size.Y)));

		Renderer->BeginFrame(OutDrawElements, Marker, Highest, ContextSize, Placement->Opacity);
		Placement->Host->GetContext()->Render();
		Renderer->EndFrame();

		// One above the last, so the next marker cannot interleave with this one. Sharing a layer
		// would let two overlapping plates draw through each other in geometry order.
		Highest = FMath::Max(Highest, Renderer->GetMaxLayerId()) + 1;
	}

	return Highest;
}

void FFolioMarkerLayer::EnsureAttached(const UWorld* World)
{
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	UGameViewportClient* Viewport = World->GetGameViewport();
	if (!Viewport)
	{
		return;
	}

	if (const TWeakPtr<SFolioMarkerLayer>* Existing = Layers.Find(Viewport); Existing && Existing->IsValid())
	{
		return;
	}

	// A closed viewport or one whose widgets a travel cleared leaves a dead entry; drop those here,
	// where the map changes anyway, rather than on a timer.
	for (auto It = Layers.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	const TSharedRef<SFolioMarkerLayer> Layer = SNew(SFolioMarkerLayer);
	Layer->SetViewport(Viewport);
	Layers.Add(Viewport, Layer);

	Viewport->AddViewportWidgetContent(Layer, GetDefault<UFolioSettings>()->MarkerLayerZOrder);
}

void FFolioMarkerLayer::DetachAll()
{
	for (const TPair<TWeakObjectPtr<UGameViewportClient>, TWeakPtr<SFolioMarkerLayer>>& Entry : Layers)
	{
		UGameViewportClient* Viewport = Entry.Key.Get();
		const TSharedPtr<SFolioMarkerLayer> Layer = Entry.Value.Pin();
		if (Viewport && Layer)
		{
			Viewport->RemoveViewportWidgetContent(Layer.ToSharedRef());
		}
	}

	Layers.Reset();
}

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioModule.h"
#include "SFolioCanvas.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Input/HittestGrid.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Tests/AutomationCommon.h"
#include "Types/PaintArgs.h"
#include "Widgets/SWindow.h"

namespace FolioScreenElementHoldTest
{
	/** One filled box. On disk under the content root, removed however the test leaves. */
	struct FScopedHoldDocument
	{
		FScopedHoldDocument()
			: Relative(TEXT("UI/folio_test_screen_element_hold.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\n")
				TEXT("body { display: block; width: 320px; height: 240px; }\n")
				TEXT("div { display: block; width: 100px; height: 40px; background-color: #ff8000; }\n")
				TEXT("</style>\n</head>\n<body>\n<div></div>\n</body>\n</rml>\n"),
				*Absolute);
		}

		~FScopedHoldDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};

	using FWeakElement = TWeakPtr<ICustomSlateElement, ESPMode::ThreadSafe>;

	struct FState
	{
		FScopedHoldDocument Doc;
		TSharedPtr<SWindow> Window;
		TSharedPtr<SFolioCanvas> Kept;
		TSharedPtr<SFolioCanvas> Dropped;
		FWeakElement Element;
		uint64 Until = 0;
	};

	TSharedRef<SFolioCanvas> MakeCanvas(const FString& Path)
	{
		const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(320.0, 240.0));
		Canvas->LoadDocument(Path);
		Canvas->Tick(FGeometry::MakeRoot(FVector2D(320.0, 240.0), FSlateLayoutTransform()), 0.0, 0.0f);
		return Canvas;
	}

	/** Paints Canvas as Slate does and returns the custom element it handed Slate, which Slate holds only weakly. */
	FWeakElement Paint(SWindow& Window, const SFolioCanvas& Canvas)
	{
		FSlateWindowElementList Elements(StaticCastSharedRef<SWindow>(Window.AsShared()));
		FHittestGrid Grid;
		const FPaintArgs Args(nullptr, Grid, FVector2D::ZeroVector, 0.0, 0.0f);
		const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(320.0, 240.0), FSlateLayoutTransform());
		Canvas.Paint(Args, Geometry, FSlateRect(0.0f, 0.0f, 320.0f, 240.0f), Elements, 0, FWidgetStyle(), true);
		const auto& Customs = Elements.GetUncachedDrawElements().Get<(uint8)EElementType::ET_Custom>();
		return Customs.Num() > 0 ? Customs[0].CustomDrawer : FWeakElement();
	}
}

/**
 * A screen document's render-thread element outlives its canvas by the frames the render thread may still be drawing.
 * Under an invalidation root Slate draws the cached element every frame without painting the canvas, so the hold a
 * paint gives runs out while the element is still drawn; a canvas destroyed then (a screen closed, a loading screen
 * dropped and collected) freed it while a frame already sent still read its draws: Folio::DrawRecorded read freed
 * memory. Needs a renderer: skipped under -nullrhi.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioScreenElementHoldTest, "Folio.Paint.ScreenElementOutlivesCanvas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioScreenElementHoldTest::RunTest(const FString&)
{
	using namespace FolioScreenElementHoldTest;

	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		AddInfo(TEXT("No renderer: skipped"));
		return true;
	}

	const TSharedRef<FState> State = MakeShared<FState>();
	State->Window = SNew(SWindow).ClientSize(FVector2D(320.0, 240.0));
	State->Dropped = MakeCanvas(State->Doc.Relative);
	State->Kept = MakeCanvas(State->Doc.Relative);
	State->Element = Paint(*State->Window, *State->Dropped);
	if (!TestTrue(TEXT("the canvas painted as one render-thread element"), State->Element.IsValid()))
	{
		return false;
	}

	// Frames pass with the element drawn from Slate's cache, the canvas not painted; another document paints, which
	// lets the first hold go. Then the canvas is destroyed.
	State->Until = GFrameCounter + 5;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		if (GFrameCounter < State->Until)
		{
			return false;
		}
		Paint(*State->Window, *State->Kept);
		State->Dropped.Reset();
		TestTrue(TEXT("a destroyed canvas's element is still held for the frames that may draw it"), State->Element.IsValid());
		State->Until = GFrameCounter + 5;
		return true;
	}));

	// Past the hold, the next paint releases it.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		if (GFrameCounter < State->Until)
		{
			return false;
		}
		Paint(*State->Window, *State->Kept);
		TestFalse(TEXT("the element is released once the hold has run out"), State->Element.IsValid());
		return true;
	}));
	return true;
}

#endif

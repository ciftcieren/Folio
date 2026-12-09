#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioDrawList.h"
#include "FolioModule.h"
#include "FolioRenderInterface.h"
#include "SFolioCanvas.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include <RmlUi/Core/Context.h>

namespace FolioRecordedGradientClipTest
{
	/** A gradient box taller than the box that clips it, as a row in a scrolled list. Removed however the test leaves. */
	struct FScopedClipDocument
	{
		FScopedClipDocument()
			: Relative(TEXT("UI/folio_test_recorded_gradient_clip.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\n")
				TEXT("body { display: block; width: 320px; height: 240px; }\n")
				TEXT("#clip { display: block; width: 100px; height: 40px; overflow: hidden; }\n")
				TEXT("#row { display: block; height: 200px; decorator: linear-gradient(180deg, #ff8000, #0080ff); }\n")
				TEXT("</style>\n</head>\n<body>\n<div id=\"clip\"><div id=\"row\"></div></div>\n</body>\n</rml>\n"),
				*Absolute);
		}

		~FScopedClipDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};
}

/**
 * A screen recording (folio.Paint.SingleElement) clips a gradient as Slate's per-draw path does. The recording built
 * the gradient's draw itself and appended it without the scissor, so a gradient-painted row in a scrolled list drew
 * whole, past its list's edges. Needs a renderer: skipped under -nullrhi.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioRecordedGradientClipTest, "Folio.Paint.RecordedGradientIsClipped",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioRecordedGradientClipTest::RunTest(const FString&)
{
	using namespace FolioRecordedGradientClipTest;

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

	const FScopedClipDocument Doc;
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(320.0, 240.0));
	Canvas->LoadDocument(Doc.Relative);
	Canvas->Tick(FGeometry::MakeRoot(FVector2D(320.0, 240.0), FSlateLayoutTransform()), 0.0, 0.0f);

	FFolioRenderInterface* Renderer = FFolioModule::Get().GetRenderInterface();
	Rml::Context* Context = Canvas->GetContext();
	if (!TestNotNull(TEXT("render interface"), Renderer) || !TestNotNull(TEXT("context"), Context))
	{
		return false;
	}

	FFolioDrawList List;
	Renderer->BeginRecording(List, FIntPoint(320, 240), /*bQuiet*/ true);
	Context->Render();
	Renderer->EndFrame();

	const TArray<FFolioDraw>& Draws = List.GetDraws();
	if (!TestTrue(TEXT("the gradient was recorded"), Draws.Num() > 0))
	{
		return false;
	}

	// Only the row draws, and it draws inside #clip: every draw carries the 100x40 scissor at the top left.
	for (const FFolioDraw& Draw : Draws)
	{
		TestEqual(TEXT("the recorded gradient carries its clip's scissor"), Draw.Scissor, FIntRect(0, 0, 100, 40));
	}
	return true;
}

#endif

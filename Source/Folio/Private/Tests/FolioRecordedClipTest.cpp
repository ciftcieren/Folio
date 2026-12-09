#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioDrawList.h"
#include "FolioModule.h"
#include "FolioRenderInterface.h"
#include "FolioScreenElement.h"
#include "SFolioCanvas.h"

#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"

#include <RmlUi/Core/Context.h>

namespace FolioRecordedClipTest
{
	/**
	 * A list 40px tall clipping a gradient row 200px tall, and below the row, wholly out of the list, a `clip: always`
	 * box with a filled child. The viewport is shorter than the hidden box's offset.
	 */
	struct FScopedClipDocument
	{
		FScopedClipDocument()
			: Relative(TEXT("UI/folio_test_recorded_clip.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\n")
				TEXT("body { display: block; width: 320px; height: 240px; }\n")
				TEXT("#list { display: block; width: 100px; height: 40px; overflow: hidden; }\n")
				TEXT("#row { display: block; height: 200px; decorator: linear-gradient(180deg, #ff8000, #0080ff); }\n")
				TEXT("#out { display: block; height: 20px; clip: always; }\n")
				TEXT("#fill { display: block; height: 20px; background-color: #ff8000; }\n")
				TEXT("</style>\n</head>\n<body>\n<div id=\"list\"><div id=\"row\"></div><div id=\"out\"><div id=\"fill\"></div></div></div>\n")
				TEXT("</body>\n</rml>\n"),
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
 * A screen recording (folio.Paint.SingleElement) clips as Slate's per-draw path does. Two defects drew a scrolled list
 * whole: a gradient's draw was recorded without the scissor, and an empty scissor was read as none, while RmlUi gives a
 * `clip: always` box wholly outside its list exactly that, the intersection of the two. Needs a renderer: skipped
 * under -nullrhi.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioRecordedClipTest, "Folio.Paint.RecordedClip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioRecordedClipTest::RunTest(const FString&)
{
	using namespace FolioRecordedClipTest;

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
	const FVector2D Size(320.0, 160.0);
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(Size);
	Canvas->LoadDocument(Doc.Relative);
	Canvas->Tick(FGeometry::MakeRoot(Size, FSlateLayoutTransform()), 0.0, 0.0f);

	FFolioRenderInterface* Renderer = FFolioModule::Get().GetRenderInterface();
	Rml::Context* Context = Canvas->GetContext();
	if (!TestNotNull(TEXT("render interface"), Renderer) || !TestNotNull(TEXT("context"), Context))
	{
		return false;
	}

	FFolioDrawList List;
	Renderer->BeginRecording(List, FIntPoint(320, 160), /*bQuiet*/ true);
	Context->Render();
	Renderer->EndFrame();

	// The gradient row draws under the list's scissor; the fill under an empty one, which hides it.
	int32 Rows = 0;
	int32 Hidden = 0;
	int32 OutsideViewport = 0;
	for (const FFolioDraw& Draw : List.GetDraws())
	{
		TestTrue(TEXT("every draw in the list is scissored"), Draw.bScissored);
		Rows += Draw.Scissor == FIntRect(0, 0, 100, 40) ? 1 : 0;
		Hidden += Draw.Scissor.Area() == 0 ? 1 : 0;
		OutsideViewport += Draw.Scissor.Width() > 0 && Draw.Scissor.Height() == 0 && Draw.Scissor.Min.Y > Size.Y ? 1 : 0;
	}
	TestEqual(TEXT("the gradient row is recorded under the list's scissor"), Rows, 1);
	TestEqual(TEXT("the box outside the list is recorded under an empty scissor"), Hidden, 1);
	TestEqual(TEXT("the zero-height scissor starts beyond the viewport"), OutsideViewport, 1);

	if (TestTrue(TEXT("the recorded screen path is enabled"), Folio::IsSingleElementEnabled()))
	{
		FWidgetRenderer WidgetRenderer(true, true);
		UTextureRenderTarget2D* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, true);
		WidgetRenderer.DrawWidget(Target, Canvas, Size, 0.0f);
		FlushRenderingCommands();
	}
	return true;
}

#endif

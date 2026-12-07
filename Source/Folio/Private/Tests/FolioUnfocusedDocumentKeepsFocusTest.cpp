#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioModule.h"
#include "SFolioCanvas.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>

namespace FolioUnfocusedDocumentKeepsFocusTest
{
	/** Two 40 px rows, a over b. On disk under the content root, removed however the test leaves. */
	struct FScopedKeepFocusDocument
	{
		FScopedKeepFocusDocument()
			: Relative(TEXT("UI/folio_test_unfocused_keeps_focus.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\n")
				TEXT("body { display: block; width: 640px; height: 480px; nav: auto; }\n")
				TEXT("div { display: block; width: 200px; height: 40px; tab-index: auto; nav: vertical; }\n")
				TEXT("</style>\n</head>\n<body>\n<div id=\"a\"></div>\n<div id=\"b\"></div>\n</body>\n</rml>\n"),
				*Absolute);
		}

		~FScopedKeepFocusDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};

	FString KeptFocusId(const SFolioCanvas& Canvas)
	{
		const Rml::Element* Focus = Canvas.GetContext() ? Canvas.GetContext()->GetFocusElement() : nullptr;
		return Focus ? FString(UTF8_TO_TCHAR(Focus->GetId().c_str())) : FString();
	}
}

/**
 * A document that does not hold Slate focus and did not receive the input leaves its focus alone when the player
 * changes device: open beside the document in use (links under a menu, a panel beside the HUD), it must not light the
 * control under the pointer or re-light the one clicked last. The document the input reaches still does
 * (Folio.Input.HoverHandsFocus).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioUnfocusedDocumentKeepsFocusTest, "Folio.Input.UnfocusedDocumentKeepsFocus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioUnfocusedDocumentKeepsFocusTest::RunTest(const FString&)
{
	
	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}

	const FolioUnfocusedDocumentKeepsFocusTest::FScopedKeepFocusDocument Doc;
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(640.0, 480.0));
	Canvas->LoadDocument(Doc.Relative);

	const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(640.0, 480.0), FSlateLayoutTransform());
	Canvas->Tick(Geometry, 0.0, 0.0f);
	if (!TestNotNull(TEXT("the document loaded"), Canvas->GetDocument()))
	{
		return false;
	}

	// On the mouse: b was clicked (focused invisibly) and the pointer rests on a.
	FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Mouse);
	Canvas->GetDocument()->GetElementById("b")->Focus(false);
	Canvas->GetContext()->ProcessMouseMove(10, 10, 0);

	// The keyboard is picked up in another document (this canvas holds no Slate focus and gets no key).
	FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Keyboard);
	TestEqual(TEXT("the unfocused document keeps the clicked control"), FolioUnfocusedDocumentKeepsFocusTest::KeptFocusId(*Canvas), FString(TEXT("b")));

	FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Keyboard);
	return true;
}

#endif

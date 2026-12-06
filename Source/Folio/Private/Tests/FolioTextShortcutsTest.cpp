#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioInput.h"
#include "FolioModule.h"
#include "SFolioCanvas.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlInput.h>

namespace FolioTextShortcutsTest
{
	/** One text field. On disk under the content root, removed however the test leaves. */
	struct FTextShortcutsDocument
	{
		FTextShortcutsDocument()
			: Relative(TEXT("UI/folio_test_text_shortcuts.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\nbody { display: block; width: 640px; height: 480px; font-family: Inter; font-size: 20px; }\n")
				TEXT("input { display: block; width: 300px; height: 40px; }\n</style>\n</head>\n<body>\n<input type=\"text\" id=\"t\"/>\n</body>\n</rml>\n"),
				*Absolute);
		}

		~FTextShortcutsDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};

	FKeyEvent MakeCtrlKey(const FKey& Key)
	{
		const FModifierKeysState Ctrl(false, false, true, false, false, false, false, false, false);
		return FKeyEvent(Key, Ctrl, 0, false, 0, 0);
	}

	void Press(SFolioCanvas& Canvas, const FGeometry& Geometry, const FKey& Key)
	{
		Canvas.OnKeyDown(Geometry, MakeCtrlKey(Key));
		Canvas.OnKeyUp(Geometry, MakeCtrlKey(Key));
		Canvas.Tick(Geometry, 0.0, 0.0f);
	}
}

/**
 * Ctrl+A, C, X and V work in a text field: select all, copy, cut and paste through the system clipboard. Letters only
 * reached a field as characters, so RmlUi's field never saw the shortcuts.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioTextShortcutsTest, "Folio.Input.TextShortcuts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioTextShortcutsTest::RunTest(const FString&)
{
	using namespace FolioTextShortcutsTest;

	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}

	const FTextShortcutsDocument Doc;
	const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(640.0, 480.0), FSlateLayoutTransform());
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(640.0, 480.0));
	Canvas->LoadDocument(Doc.Relative);
	Canvas->Tick(Geometry, 0.0, 0.0f);
	if (!TestNotNull(TEXT("the document loaded"), Canvas->GetDocument()))
	{
		return false;
	}

	auto* Field = rmlui_dynamic_cast<Rml::ElementFormControlInput*>(Canvas->GetDocument()->GetElementById("t"));
	if (!TestNotNull(TEXT("the field"), Field))
	{
		return false;
	}
	Field->Focus(true);
	for (const TCHAR Character : FString(TEXT("key")))
	{
		Canvas->OnKeyChar(Geometry, FCharacterEvent(Character, FModifierKeysState(), 0, false));
	}
	Canvas->Tick(Geometry, 0.0, 0.0f);
	TestEqual(TEXT("typed"), FString(UTF8_TO_TCHAR(Field->GetValue().c_str())), FString(TEXT("key")));

	FString Saved;
	FPlatformApplicationMisc::ClipboardPaste(Saved);
	FPlatformApplicationMisc::ClipboardCopy(TEXT(""));

	Press(*Canvas, Geometry, EKeys::A);
	Press(*Canvas, Geometry, EKeys::C);
	FString Copied;
	FPlatformApplicationMisc::ClipboardPaste(Copied);
	TestEqual(TEXT("Ctrl+A then Ctrl+C copies the whole value"), Copied, FString(TEXT("key")));

	Press(*Canvas, Geometry, EKeys::X);
	TestEqual(TEXT("Ctrl+X cuts it"), FString(UTF8_TO_TCHAR(Field->GetValue().c_str())), FString());

	Press(*Canvas, Geometry, EKeys::V);
	Press(*Canvas, Geometry, EKeys::V);
	TestEqual(TEXT("Ctrl+V pastes"), FString(UTF8_TO_TCHAR(Field->GetValue().c_str())), FString(TEXT("keykey")));

	FPlatformApplicationMisc::ClipboardCopy(*Saved);

	// The caret and selection can be read and put back (a field swapped for its twin keeps them).
	TestTrue(TEXT("a selection is set"), Folio::SetTextSelection(Field, 2, 5));
	int32 Start = 0;
	int32 End = 0;
	TestTrue(TEXT("and read"), Folio::GetTextSelection(Field, Start, End));
	TestTrue(TEXT("as it was set"), Start == 2 && End == 5);
	TestFalse(TEXT("an element that is not a text field has none"), Folio::GetTextSelection(Canvas->GetDocument(), Start, End));
	return true;
}

#endif

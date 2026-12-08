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

namespace FolioHoverHandsFocusTest
{
	/** Five 40 px rows stacked from the top: a, b, c, a text field t, and x, which the keyboard and the pad may not
	    focus (as everything outside an open popup). On disk under the content root, removed however the test leaves. */
	struct FScopedHoverDocument
	{
		FScopedHoverDocument()
			: Relative(TEXT("UI/folio_test_hover_hands_focus.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\n")
				TEXT("body { display: block; width: 640px; height: 480px; nav: auto; font-family: Inter; font-size: 20px; }\n")
				TEXT("div, input { display: block; width: 200px; height: 40px; tab-index: auto; nav: vertical; }\n")
				TEXT("body:not(.folio-device-mouse) #x { focus: none; }\n")
				TEXT("</style>\n</head>\n<body>\n")
				TEXT("<div id=\"a\"></div>\n<div id=\"b\"></div>\n<div id=\"c\"></div>\n<input type=\"text\" id=\"t\"/>\n<div id=\"x\"></div>\n")
				TEXT("</body>\n</rml>\n"),
				*Absolute);
		}

		~FScopedHoverDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};

	FKeyEvent HoverKey(const FKey& Key)
	{
		return FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0);
	}

	FString FocusId(const SFolioCanvas& Canvas)
	{
		const Rml::Element* Focus = Canvas.GetContext() ? Canvas.GetContext()->GetFocusElement() : nullptr;
		return Focus ? FString(UTF8_TO_TCHAR(Focus->GetId().c_str())) : FString();
	}

	/** Back on the mouse with Clicked focused (as a click leaves it) and the pointer resting at height Y. */
	void UseMouse(SFolioCanvas& Canvas, const char* Clicked, const int Y)
	{
		FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Mouse);
		Canvas.GetDocument()->GetElementById(Clicked)->Focus(false);
		Canvas.GetContext()->ProcessMouseMove(10, Y, 0);
	}
}

/**
 * Picking up the keyboard or the pad with the pointer resting on a control starts from that control: the key that
 * switches the device acts on the hovered control, not on the one clicked last. A text field being typed into keeps
 * the keys, and a control the new device may not focus (outside an open popup) is passed over.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioHoverHandsFocusTest, "Folio.Input.HoverHandsFocus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioHoverHandsFocusTest::RunTest(const FString&)
{
	using namespace FolioHoverHandsFocusTest;

	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}

	const FScopedHoverDocument Doc;
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(640.0, 480.0));
	Canvas->LoadDocument(Doc.Relative);

	const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(640.0, 480.0), FSlateLayoutTransform());
	Canvas->Tick(Geometry, 0.0, 0.0f);
	if (!TestNotNull(TEXT("the document loaded"), Canvas->GetDocument()))
	{
		return false;
	}
	FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Keyboard);

	// Clicked a, pointer resting on b: the keyboard's first down starts from b.
	UseMouse(*Canvas, "a", 50);
	Canvas->OnKeyDown(Geometry, HoverKey(EKeys::Down));
	Canvas->OnKeyUp(Geometry, HoverKey(EKeys::Down));
	TestEqual(TEXT("the keyboard navigates from the hovered row"), FocusId(*Canvas), FString(TEXT("c")));

	// The same for the pad.
	UseMouse(*Canvas, "a", 50);
	Canvas->OnKeyDown(Geometry, HoverKey(EKeys::Gamepad_DPad_Down));
	Canvas->OnKeyUp(Geometry, HoverKey(EKeys::Gamepad_DPad_Down));
	TestEqual(TEXT("the pad navigates from the hovered row"), FocusId(*Canvas), FString(TEXT("c")));

	// Typing in the text field with the pointer on a: S is a letter, focus stays in the field.
	UseMouse(*Canvas, "t", 10);
	Canvas->OnKeyDown(Geometry, HoverKey(EKeys::S));
	Canvas->OnKeyUp(Geometry, HoverKey(EKeys::S));
	TestEqual(TEXT("a field being typed into keeps the keys"), FocusId(*Canvas), FString(TEXT("t")));

	// Pointer on x, which the keyboard may not focus: the key starts from the clicked row as before.
	UseMouse(*Canvas, "a", 170);
	Canvas->OnKeyDown(Geometry, HoverKey(EKeys::Down));
	Canvas->OnKeyUp(Geometry, HoverKey(EKeys::Down));
	TestEqual(TEXT("a control the keyboard may not focus is passed over"), FocusId(*Canvas), FString(TEXT("b")));

	FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Keyboard);
	return true;
}

#endif

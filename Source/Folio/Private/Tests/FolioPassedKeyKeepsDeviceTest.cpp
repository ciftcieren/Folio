#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioModule.h"
#include "SFolioCanvas.h"

#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>

namespace FolioPassedKeyKeepsDeviceTest
{
	/** A 200 px panel of two focusable rows in the top-left corner of a body that takes no pointer, as a window over a
	    world the game keeps its input for. On disk under the content root, removed however the test leaves. */
	struct FScopedPanelDocument
	{
		FScopedPanelDocument()
			: Relative(TEXT("UI/folio_test_passed_key_keeps_device.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\n")
				TEXT("body { display: block; width: 640px; height: 480px; pointer-events: none; font-family: Inter; font-size: 20px; }\n")
				TEXT("#panel { display: block; width: 200px; height: 200px; pointer-events: auto; }\n")
				TEXT("#panel div { display: block; height: 40px; tab-index: auto; }\n")
				TEXT("#t { display: block; width: 180px; height: 30px; }\n")
				TEXT("</style>\n</head>\n<body>\n<div id=\"panel\"><div id=\"a\"></div><div id=\"b\"></div><input id=\"t\" type=\"text\"/></div>\n</body>\n</rml>\n"),
				*Absolute);
		}

		~FScopedPanelDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};

	/** Sets a console variable for the test's length and puts the old value back. */
	struct FScopedCVar
	{
		FScopedCVar(const TCHAR* Name, const int32 Value) : Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable)
			{
				Old = Variable->GetInt();
				Variable->Set(Value, ECVF_SetByCode);
			}
		}

		~FScopedCVar()
		{
			if (Variable)
			{
				Variable->Set(Old, ECVF_SetByCode);
			}
		}

		IConsoleVariable* Variable = nullptr;
		int32 Old = 0;
	};

	FKeyEvent PassedKey(const FKey& Key)
	{
		return FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0);
	}

	FPointerEvent MakePointer(const FVector2D& At, const FVector2D& From, const float Wheel = 0.0f)
	{
		return FPointerEvent(0, At, From, TSet<FKey>(), EKeys::Invalid, Wheel, FModifierKeysState());
	}
}

/**
 * A key a document passes on to the game leaves the input device alone: W while walking past a window that leaves the
 * game its input must not turn the pointer's document into a keyboard one, which lights the focus ring and moves focus
 * on every press. A key the document uses still switches it. With pass-through, the wheel over the window's content
 * stays with the window even when nothing scrolls, and over empty space goes on to the game.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioPassedKeyKeepsDeviceTest, "Folio.Input.PassedKeyKeepsDevice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioPassedKeyKeepsDeviceTest::RunTest(const FString&)
{
	using namespace FolioPassedKeyKeepsDeviceTest;

	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}

	// WASD navigation off, as a game that walks with them sets it.
	const FScopedCVar NoWasd(TEXT("folio.Nav.WASD"), 0);

	const FScopedPanelDocument Doc;
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(640.0, 480.0));
	Canvas->LoadDocument(Doc.Relative);
	const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(640.0, 480.0), FSlateLayoutTransform());
	Canvas->Tick(Geometry, 0.0, 0.0f);
	if (!TestNotNull(TEXT("the document loaded"), Canvas->GetDocument()))
	{
		return false;
	}

	// On the mouse, over the panel, with b clicked.
	Canvas->OnMouseMove(Geometry, MakePointer(FVector2D(50.0, 70.0), FVector2D(0.0, 0.0)));
	FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Mouse);
	Canvas->GetDocument()->GetElementById("b")->Focus(false);
	Canvas->Tick(Geometry, 0.1, 0.1f);

	const FReply Walk = Canvas->OnKeyDown(Geometry, PassedKey(EKeys::W));
	Canvas->OnKeyUp(Geometry, PassedKey(EKeys::W));
	TestFalse(TEXT("W goes on to the game"), Walk.IsEventHandled());
	TestEqual(TEXT("W leaves the device on the mouse"), FFolioModule::Get().GetInputDevice(), Folio::EInputDevice::Mouse);
	const Rml::Element* Focus = Canvas->GetContext()->GetFocusElement();
	TestTrue(TEXT("W leaves focus where the click put it"), Focus && Focus->GetId() == "b");

	const FReply Tab = Canvas->OnKeyDown(Geometry, PassedKey(EKeys::Tab));
	Canvas->OnKeyUp(Geometry, PassedKey(EKeys::Tab));
	TestTrue(TEXT("Tab stays with the document"), Tab.IsEventHandled());
	TestEqual(TEXT("Tab switches the device to the keyboard"), FFolioModule::Get().GetInputDevice(), Folio::EInputDevice::Keyboard);

	// The wheel with pass-through: kept over the panel though nothing in it scrolls, passed on over empty space.
	Canvas->SetPassThroughEmptySpace(true);
	FFolioModule::Get().SetInputDevice(Folio::EInputDevice::Mouse);
	Canvas->OnMouseMove(Geometry, MakePointer(FVector2D(60.0, 60.0), FVector2D(50.0, 70.0)));
	Canvas->Tick(Geometry, 0.2, 0.1f);
	TestTrue(TEXT("a notch over the window stays with it"), Canvas->OnMouseWheel(Geometry, MakePointer(FVector2D(60.0, 60.0), FVector2D(60.0, 60.0), -1.0f)).IsEventHandled());
	Canvas->OnMouseMove(Geometry, MakePointer(FVector2D(500.0, 400.0), FVector2D(60.0, 60.0)));
	Canvas->Tick(Geometry, 0.3, 0.1f);
	TestFalse(TEXT("a notch over empty space goes on to the game"), Canvas->OnMouseWheel(Geometry, MakePointer(FVector2D(500.0, 400.0), FVector2D(500.0, 400.0), -1.0f)).IsEventHandled());

	// A letter typed into a field is the field's: W arrives again as a character and goes into it, and its press is
	// kept from a game that keeps its input under the window (it walked the character while a search was typed).
	Canvas->GetDocument()->GetElementById("t")->Focus(false);
	Canvas->Tick(Geometry, 0.4, 0.1f);
	const FReply Typed = Canvas->OnKeyDown(Geometry, PassedKey(EKeys::W));
	Canvas->OnKeyChar(Geometry, FCharacterEvent(TEXT('w'), FModifierKeysState(), 0, false));
	const FReply TypedUp = Canvas->OnKeyUp(Geometry, PassedKey(EKeys::W));
	Canvas->Tick(Geometry, 0.5, 0.1f);
	TestTrue(TEXT("W typed into a field is kept from the game"), Typed.IsEventHandled());
	TestTrue(TEXT("its release too"), TypedUp.IsEventHandled());
	TestEqual(TEXT("W goes into the field"), FString(Canvas->GetDocument()->GetElementById("t")->GetAttribute<Rml::String>("value", "").c_str()), FString(TEXT("w")));
	return true;
}

#endif

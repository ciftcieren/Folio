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
#include <RmlUi/Core/EventListener.h>

namespace FolioPadKeyUpTest
{
	/** One focusable box. On disk under the content root, removed however the test leaves. */
	struct FPadKeyUpDocument
	{
		FPadKeyUpDocument()
			: Relative(TEXT("UI/folio_test_pad_key_up.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\n")
				TEXT("body { display: block; width: 640px; height: 480px; nav: auto; }\n")
				TEXT("div { display: block; width: 200px; height: 40px; tab-index: auto; nav: vertical; }\n")
				TEXT("</style>\n</head>\n<body>\n<div id=\"h\"></div>\n</body>\n</rml>\n"),
				*Absolute);
		}

		~FPadKeyUpDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};

	/** Counts the presses and releases of one key that reach an element. */
	class FKeyCounter final : public Rml::EventListener
	{
	public:
		explicit FKeyCounter(const Rml::Input::KeyIdentifier InKey) : Key(InKey) {}

		virtual void ProcessEvent(Rml::Event& Event) override
		{
			if (Event.GetParameter<int>("key_identifier", Rml::Input::KI_UNKNOWN) != Key)
			{
				return;
			}
			(Event.GetId() == Rml::EventId::Keydown ? Downs : Ups)++;
		}

		Rml::Input::KeyIdentifier Key;
		int32 Downs = 0;
		int32 Ups = 0;
	};

	FKeyEvent MakeKey(const FKey& Key)
	{
		return FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0);
	}
}

/**
 * The pad's buttons reach a document as the navigation keys they stand for, and are released as them too: confirm
 * held on the pad is a return key down, then a return key up, so a control can act while it is held.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioPadKeyUpTest, "Folio.Input.PadKeyUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioPadKeyUpTest::RunTest(const FString&)
{
	using namespace FolioPadKeyUpTest;

	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}

	const FPadKeyUpDocument Doc;
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(640.0, 480.0));
	Canvas->LoadDocument(Doc.Relative);

	const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(640.0, 480.0), FSlateLayoutTransform());
	Canvas->Tick(Geometry, 0.0, 0.0f);
	if (!TestNotNull(TEXT("the document loaded"), Canvas->GetDocument()))
	{
		return false;
	}

	Rml::Element* Held = Canvas->GetDocument()->GetElementById("h");
	Held->Focus(true);
	FKeyCounter Counter(Rml::Input::KI_RETURN);
	Held->AddEventListener(Rml::EventId::Keydown, &Counter);
	Held->AddEventListener(Rml::EventId::Keyup, &Counter);

	Canvas->OnKeyDown(Geometry, MakeKey(EKeys::Gamepad_FaceButton_Bottom));
	Canvas->OnKeyUp(Geometry, MakeKey(EKeys::Gamepad_FaceButton_Bottom));
	TestEqual(TEXT("the pad's confirm goes down as return"), Counter.Downs, 1);
	TestEqual(TEXT("and comes up as return"), Counter.Ups, 1);

	Canvas->OnKeyDown(Geometry, MakeKey(EKeys::Enter));
	Canvas->OnKeyUp(Geometry, MakeKey(EKeys::Enter));
	TestEqual(TEXT("the keyboard's return is unchanged"), Counter.Ups, 2);

	Held->RemoveEventListener(Rml::EventId::Keydown, &Counter);
	Held->RemoveEventListener(Rml::EventId::Keyup, &Counter);
	return true;
}

#endif

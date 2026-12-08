#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioModule.h"
#include "SFolioCanvas.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlInput.h>

/**
 * A key's release goes where its press went. A field opened by Enter gets Enter's release, but its press went to the
 * game: handled here, Enhanced Input kept Enter held and the next Enter did nothing. A key pressed while the canvas has
 * focus is still released to the document.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioReleaseFollowsPressTest, "Folio.Input.ReleaseFollowsPress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioReleaseFollowsPressTest::RunTest(const FString&)
{
	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}

	const FString Relative(TEXT("UI/folio_test_release_follows_press.rml"));
	const FString Absolute = FPaths::ProjectDir() / Relative;
	FFileHelper::SaveStringToFile(
		TEXT("<rml>\n<head>\n<title>t</title>\n<style>\nbody { display: block; width: 640px; height: 480px; font-family: Inter; font-size: 20px; }\n")
		TEXT("input { display: block; width: 300px; height: 40px; }\n</style>\n</head>\n<body>\n<input type=\"text\" id=\"t\"/>\n</body>\n</rml>\n"),
		*Absolute);
	ON_SCOPE_EXIT { IFileManager::Get().Delete(*Absolute, false, true, true); };

	const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(640.0, 480.0), FSlateLayoutTransform());
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(640.0, 480.0));
	Canvas->LoadDocument(Relative);
	Canvas->Tick(Geometry, 0.0, 0.0f);
	auto* Field = Canvas->GetDocument() ? rmlui_dynamic_cast<Rml::ElementFormControlInput*>(Canvas->GetDocument()->GetElementById("t")) : nullptr;
	if (!TestNotNull(TEXT("the field"), Field))
	{
		return false;
	}
	Field->Focus(true);
	Canvas->Tick(Geometry, 0.0, 0.0f);

	const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
	const FKeyEvent W(EKeys::W, FModifierKeysState(), 0, false, 0, 0);
	TestFalse(TEXT("Enter released here after a press in the game goes back to the game"), Canvas->OnKeyUp(Geometry, Enter).IsEventHandled());
	TestFalse(TEXT("a movement key held into the field is released to the game"), Canvas->OnKeyUp(Geometry, W).IsEventHandled());

	Canvas->OnKeyDown(Geometry, Enter);
	TestTrue(TEXT("Enter pressed and released in the field stays the field's"), Canvas->OnKeyUp(Geometry, Enter).IsEventHandled());
	Canvas->OnKeyDown(Geometry, W);
	TestTrue(TEXT("a letter typed into the field stays the field's"), Canvas->OnKeyUp(Geometry, W).IsEventHandled());
	return true;
}

#endif

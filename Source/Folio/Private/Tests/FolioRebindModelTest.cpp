#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioModule.h"
#include "FolioReload.h"
#include "FolioTestViewModel.h"
#include "SFolioCanvas.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>

namespace FolioRebindModelTest
{
	/** One line showing the model's player name. On disk under the content root, removed however the test leaves. */
	struct FRebindModelDocument
	{
		FRebindModelDocument()
			: Relative(TEXT("UI/folio_test_rebind_model.rml"))
			, Absolute(FPaths::ProjectDir() / Relative)
		{
			FFileHelper::SaveStringToFile(
				TEXT("<rml>\n<head>\n<title>t</title>\n<style>\nbody { display: block; width: 640px; height: 480px; }\n</style>\n</head>\n")
				TEXT("<body data-model=\"m\">\n<p id=\"v\">{{ PlayerName }}</p>\n</body>\n</rml>\n"),
				*Absolute);
		}

		~FRebindModelDocument()
		{
			IFileManager::Get().Delete(*Absolute, false, true, true);
		}

		FString Relative;
		FString Absolute;
	};

	FString Shown(SFolioCanvas& Canvas, const FGeometry& Geometry)
	{
		Canvas.Tick(Geometry, 0.0, 0.0f);
		const Rml::Element* Line = Canvas.GetDocument() ? Canvas.GetDocument()->GetElementById("v") : nullptr;
		return Line ? FString(UTF8_TO_TCHAR(Line->GetInnerRML().c_str())) : FString();
	}
}

/**
 * Binding a model name that is already bound to another object replaces it, and the reloaded document reads the new
 * object. A widget reused from a CommonUI layer pool for a new screen binds the same name to a new view model; the
 * document kept the first object, so the new screen's commands reached the old screen's model.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioRebindModelTest, "Folio.ViewModel.Rebind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioRebindModelTest::RunTest(const FString&)
{
	using namespace FolioRebindModelTest;

	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		AddError(TEXT("RmlUi is not initialised"));
		return false;
	}

	const FRebindModelDocument Doc;
	const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(640.0, 480.0), FSlateLayoutTransform());
	const TSharedRef<SFolioCanvas> Canvas = SNew(SFolioCanvas).DesiredSize(FVector2D(640.0, 480.0));
	Canvas->Tick(Geometry, 0.0, 0.0f);

	TStrongObjectPtr<UFolioTestPlainModel> First(NewObject<UFolioTestPlainModel>());
	TStrongObjectPtr<UFolioTestPlainModel> Second(NewObject<UFolioTestPlainModel>());
	First->PlayerName = TEXT("first");
	Second->PlayerName = TEXT("second");

	TestTrue(TEXT("the first object binds"), Canvas->BindObjectModel(TEXT("m"), First.Get()));
	Canvas->LoadDocument(Doc.Relative);
	TestEqual(TEXT("the document reads the first object"), Shown(*Canvas, Geometry), FString(TEXT("first")));

	TestTrue(TEXT("binding the same object again is accepted"), Canvas->BindObjectModel(TEXT("m"), First.Get()));
	TestTrue(TEXT("another object under the same name binds"), Canvas->BindObjectModel(TEXT("m"), Second.Get()));
	Canvas->ReloadDocument();
	TestEqual(TEXT("the reloaded document reads the new object"), Shown(*Canvas, Geometry), FString(TEXT("second")));

	// Nothing focused but the document itself: a reload has no focus to put back (it warned that it could not find
	// "body:nth-of-type(1)" every time).
	Canvas->GetDocument()->Focus();
	TestTrue(TEXT("the document holding focus is not recorded as a focus to restore"),
		Folio::Reload::CaptureDocumentState(Canvas->GetContext(), Canvas->GetDocument()).FocusPath.IsEmpty());
	return true;
}

#endif

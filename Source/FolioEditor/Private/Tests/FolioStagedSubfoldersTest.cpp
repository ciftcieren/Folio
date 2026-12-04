#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioLevelActions.h"

/**
 * The startup packaging check accepts a project that stages only part of its UI tree, as long as the rest is
 * named as deliberately left out. A file under neither is reported; a directory covers a path only at a path
 * boundary, so a left-out "UI/dev" does not hide "UI/devices".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioStagedSubfoldersTest, "Folio.Packaging.StagedSubfolders",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioStagedSubfoldersTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Files = {
		TEXT("C:/Game/UI/theme/oryo.rcss"),
		TEXT("C:/Game/UI/lib/window.rml"),
		TEXT("C:/Game/UI/dev/gallery.rml"),
		TEXT("C:/Game/UI/mock/gallery.json"),
		TEXT("C:/Game/UI/devices/pad.rml"),
		TEXT("C:/Game/UI/screens/menu.rml"),
	};
	const TArray<FString> Staged = { TEXT("C:/Game/UI/theme"), TEXT("C:/Game/UI/lib/") };
	const TArray<FString> LeftOut = { TEXT("C:/Game/UI/dev"), TEXT("C:/Game/UI/mock") };

	const TArray<FString> Unstaged = FolioLevelActions::FindUnstagedFiles(Files, Staged, LeftOut);
	TestEqual(TEXT("Only the files under neither a staged nor a left-out directory"), Unstaged.Num(), 2);
	TestTrue(TEXT("A left-out directory does not cover a sibling sharing its prefix"), Unstaged.Contains(TEXT("C:/Game/UI/devices/pad.rml")));
	TestTrue(TEXT("A directory nobody staged is reported"), Unstaged.Contains(TEXT("C:/Game/UI/screens/menu.rml")));

	const TArray<FString> WholeTree = FolioLevelActions::FindUnstagedFiles(Files, { TEXT("C:/Game/UI") }, {});
	TestEqual(TEXT("Staging the whole tree covers every file"), WholeTree.Num(), 0);

	const TArray<FString> Parent = FolioLevelActions::FindUnstagedFiles(Files, { TEXT("C:/Game") }, {});
	TestEqual(TEXT("Staging a directory above the tree covers it"), Parent.Num(), 0);
	return true;
}

#endif

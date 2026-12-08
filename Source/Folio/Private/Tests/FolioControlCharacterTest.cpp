#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioModule.h"
#include "FolioRmlUi.h"

#include "FolioCore/FolioFontEngine.h"

#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"

/**
 * A control character has no width and no glyph. A text field keeps its line breaks in its lines, and they were shaped
 * as the face's .notdef: a box at the end of every line of a multi-line field.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioControlCharacterTest, "Folio.Font.ControlCharacters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFolioControlCharacterTest::RunTest(const FString&)
{
	Folio::FFolioFontEngine* Engine = FFolioModule::IsAvailable() ? FFolioModule::Get().GetFontEngine() : nullptr;
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("Folio"));
	if (!Engine || !Plugin)
	{
		AddError(TEXT("no font engine or no Folio plugin"));
		return false;
	}

	const FString Fonts = FPaths::ConvertRelativePathToFull(Plugin->GetBaseDir()) / TEXT("fonts");
	if (!TestTrue(TEXT("the face registers"), Engine->RegisterVariableFace(Folio::ToRmlString(Fonts / TEXT("Inter-Variable.ttf")),
			"folio-control-test", Rml::Style::FontStyle::Normal, {})))
	{
		return false;
	}
	const Rml::FontFaceHandle Handle = Engine->GetFontFaceHandle("folio-control-test", Rml::Style::FontStyle::Normal, Rml::Style::FontWeight::Normal, 48);
	const Rml::String Language;
	const Rml::TextShapingContext Context{Language, Rml::Style::Direction::Ltr, Rml::Style::FontKerning::Auto, 0.0f};
	const auto Measure = [&](const Rml::String& Text) { return Engine->GetStringWidth(Handle, Text, Context, Rml::Character::Null); };

	TestEqual(TEXT("a line break adds no width"), Measure("ab\n"), Measure("ab"));
	TestEqual(TEXT("nor does a tab or a carriage return"), Measure("a\r\tb"), Measure("ab"));
	return true;
}

#endif

#include "FolioInput.h"

#include "InputCoreTypes.h"
#include "Engine/Console.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"

#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <RmlUi/Core/Elements/ElementFormControlTextArea.h>

namespace Folio
{
	int32 ToRmlModifiers(const FModifierKeysState& Modifiers)
	{
		int32 Result = 0;
		if (Modifiers.IsControlDown()) { Result |= Rml::Input::KM_CTRL; }
		if (Modifiers.IsShiftDown())   { Result |= Rml::Input::KM_SHIFT; }
		if (Modifiers.IsAltDown())     { Result |= Rml::Input::KM_ALT; }
		if (Modifiers.AreCapsLocked()) { Result |= Rml::Input::KM_CAPSLOCK; }
		return Result;
	}

	int32 ToRmlMouseButton(const FKey& Key)
	{
		if (Key == EKeys::LeftMouseButton)   { return 0; }
		if (Key == EKeys::RightMouseButton)  { return 1; }
		if (Key == EKeys::MiddleMouseButton) { return 2; }
		return -1;
	}

	Rml::Input::KeyIdentifier ToRmlKey(const FKey& Key)
	{
		using namespace Rml::Input;

		// Navigation. Everything directional funnels through these four, whatever produced it.
		if (Key == EKeys::Up)    { return KI_UP; }
		if (Key == EKeys::Down)  { return KI_DOWN; }
		if (Key == EKeys::Left)  { return KI_LEFT; }
		if (Key == EKeys::Right) { return KI_RIGHT; }

		// Activation. RmlUi turns Return and Space on a focused element into a click.
		if (Key == EKeys::Enter)       { return KI_RETURN; }
		if (Key == EKeys::SpaceBar)    { return KI_SPACE; }
		if (Key == EKeys::Escape)      { return KI_ESCAPE; }
		if (Key == EKeys::Tab)         { return KI_TAB; }

		// Text editing.
		if (Key == EKeys::BackSpace)   { return KI_BACK; }
		if (Key == EKeys::Delete)      { return KI_DELETE; }
		if (Key == EKeys::Home)        { return KI_HOME; }
		if (Key == EKeys::End)         { return KI_END; }
		if (Key == EKeys::PageUp)      { return KI_PRIOR; }
		if (Key == EKeys::PageDown)    { return KI_NEXT; }
		if (Key == EKeys::Insert)      { return KI_INSERT; }

		return KI_UNKNOWN;
	}

	Rml::Input::KeyIdentifier ToRmlEditShortcut(const FKey& Key)
	{
		using namespace Rml::Input;

		if (Key == EKeys::A) { return KI_A; }
		if (Key == EKeys::C) { return KI_C; }
		if (Key == EKeys::X) { return KI_X; }
		if (Key == EKeys::V) { return KI_V; }
		return KI_UNKNOWN;
	}

	bool GetTextSelection(const Rml::Element* Element, int32& OutStart, int32& OutEnd)
	{
		int Start = 0;
		int End = 0;
		if (const auto* Input = rmlui_dynamic_cast<const Rml::ElementFormControlInput*>(Element))
		{
			Input->GetSelection(&Start, &End, nullptr);
		}
		else if (const auto* TextArea = rmlui_dynamic_cast<const Rml::ElementFormControlTextArea*>(Element))
		{
			TextArea->GetSelection(&Start, &End, nullptr);
		}
		else
		{
			return false;
		}
		OutStart = Start;
		OutEnd = End;
		return true;
	}

	bool SetTextSelection(Rml::Element* Element, const int32 Start, const int32 End)
	{
		if (auto* Input = rmlui_dynamic_cast<Rml::ElementFormControlInput*>(Element))
		{
			Input->SetSelectionRange(Start, End);
			return true;
		}
		if (auto* TextArea = rmlui_dynamic_cast<Rml::ElementFormControlTextArea*>(Element))
		{
			TextArea->SetSelectionRange(Start, End);
			return true;
		}
		return false;
	}

	bool IsConsoleOpen()
	{
		const UGameViewportClient* Viewport = GEngine ? GEngine->GameViewport : nullptr;
		const UConsole* Console = Viewport ? Viewport->ViewportConsole : nullptr;
		return Console && Console->ConsoleActive();
	}
}

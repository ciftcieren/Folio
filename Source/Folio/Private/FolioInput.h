#pragma once

#include "FolioRmlUi.h"

struct FKey;
class FModifierKeysState;

/**
 * Translation between Unreal's input and RmlUi's.
 *
 * Deliberately thin. Directional input is remapped to KI_UP/DOWN/LEFT/RIGHT by the input
 * layer rather than here, so gamepad, arrows, WASD and IJKL all arrive as the same four keys
 * and RmlUi never learns what produced them.
 */
namespace Folio
{
	/** RmlUi's modifier bitfield, from Slate's modifier state. */
	int32 ToRmlModifiers(const FModifierKeysState& Modifiers);

	/**
	 * RmlUi's key identifier for an Unreal key, or KI_UNKNOWN.
	 *
	 * Only what a UI needs: navigation, activation, editing and text entry. A key with no
	 * meaning to RmlUi is better left unmapped than mapped to something arbitrary.
	 */
	Rml::Input::KeyIdentifier ToRmlKey(const FKey& Key);

	/** The letter of a text field's clipboard shortcut with Ctrl (select all, copy, cut, paste): A, C, X, V. Unknown
	    for any other key. Letters are not in ToRmlKey: they reach a field as characters. */
	Rml::Input::KeyIdentifier ToRmlEditShortcut(const FKey& Key);

	/** The caret and selection of a text field (an input or a textarea) in characters, Start == End for a caret
	    alone. False if Element is not a text field. */
	bool GetTextSelection(const Rml::Element* Element, int32& OutStart, int32& OutEnd);

	/** Sets a text field's selection, Start == End for a caret alone. False if Element is not a text field. */
	bool SetTextSelection(Rml::Element* Element, int32 Start, int32 End);

	/** RmlUi's button index, or -1 for a button it does not model. */
	int32 ToRmlMouseButton(const FKey& Key);

	/**
	 * Whether the viewport console is open.
	 *
	 * It reads the keyboard through the game viewport widget and takes focus for itself, so a document
	 * that answers a key or takes focus back while it is up is a console nothing can be typed into.
	 */
	bool IsConsoleOpen();
}

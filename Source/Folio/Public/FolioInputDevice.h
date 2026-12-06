#pragma once

#include "CoreMinimal.h"

namespace Folio
{
	/**
	 * Whether a pad is what the player has in hand, across every document in the process.
	 *
	 * Folio learns the device from input its own canvas receives. That covers a menu and never covers
	 * a HUD: a canvas that takes no focus sees no input at all, so a pad picked up during play leaves
	 * every world prompt still drawing a keyboard key. A game tells Folio the answer from whatever
	 * does watch input everywhere - CommonInput's pre-processor, say - and this is how.
	 *
	 * Only the pad boundary, because that is the whole of what a game can improve on: which of a mouse
	 * and a keyboard is in use is a finer question, Folio answers it from the event it saw, and that
	 * answer decides whether a cursor is on screen. Setting the pad off leaves the keyboard.
	 *
	 * A bool rather than Folio's own device enum: that type lives in FolioCore, which is private to
	 * this plugin, so a public header cannot name it.
	 */
	FOLIO_API bool IsGamepadInput();

	/**
	 * Whether the pointer is what the player is using, as Folio last saw it: false for a keyboard or a pad.
	 *
	 * For a document's model that treats a focus change differently from a click. Focus moves under a mouse
	 * too - a click that lands on nothing focusable leaves the document's first element focused again - and only
	 * a keyboard or pad player is stepping through it.
	 */
	FOLIO_API bool IsMouseInput();

	FOLIO_API void SetGamepadInput(bool bGamepad);
}

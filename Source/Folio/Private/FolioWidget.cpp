#include "FolioWidget.h"

#include "FolioInput.h"
#include "FolioModule.h"
#include "FolioRmlUi.h"

#include "FolioCore/FolioTextElement.h"
#include "FolioTextures.h"
#include "FolioThreading.h"
#include "SFolioCanvas.h"

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/PropertyDictionary.h>
#include <RmlUi/Core/StyleSheetSpecification.h>

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SNullWidget.h"

#define LOCTEXT_NAMESPACE "Folio"

TSharedRef<SWidget> UFolioWidget::RebuildWidget()
{
	// A designer preview has no RmlUi and must not try to build one: the module reports its own
	// failure, and a null widget here keeps the palette usable either way.
	if (!FFolioModule::IsAvailable() || !FFolioModule::Get().IsRmlInitialised())
	{
		return SNullWidget::NullWidget;
	}

	// The document kept from before the last release (bKeepDocumentWhenReleased): the same canvas, nothing reloaded.
	if (Canvas.IsValid())
	{
		return Canvas.ToSharedRef();
	}

	// Built with no document on purpose. A document resolves its bindings as it loads, so every model
	// has to exist first; passing the path here would load it before ApplyBindings could run and every
	// binding would render as literal braces.
	Canvas = SNew(SFolioCanvas)
		.DesiredSize(DesiredSize)
		.Interactive(bInteractive)
		.PassThroughEmptySpace(bPassThroughEmptySpace)
		.ScaleFollow(ScaleFollow)
		.Scale(Scale)
		.MinScale(MinScale)
		.MaxScale(MaxScale)
		.Supersample(Supersample)
		.SizeToContent(bSizeToContent)
		.MaxContentWidth(MaxContentWidth);

	// Once a canvas exists there is something to filter against. Dropped in ReleaseSlateResources,
	// which is also where the canvas goes.
	if (!RevealHandle.IsValid() && FFolioModule::IsAvailable())
	{
		RevealHandle = FFolioModule::Get().OnTextRevealed().AddUObject(this, &UFolioWidget::HandleTextRevealed);
	}

	Canvas->OnBack.BindWeakLambda(this, [this] { OnBack.Broadcast(); });
	Canvas->OnUnclaimedKey.BindWeakLambda(this, [this](const FKey Key) { OnUnclaimedKey.Broadcast(Key); });

	for (const FKey& Key : ClaimedKeys)
	{
		Canvas->ClaimKey(Key);
	}

	ApplyBindings();
	Canvas->LoadDocument(DocumentPath);

	return Canvas.ToSharedRef();
}

void UFolioWidget::ApplyBindings()
{
	if (!Canvas.IsValid())
	{
		return;
	}

	for (const FFolioViewModelBinding& Binding : Bindings)
	{
		// Bound already to the same object is a no-op in the host; to another object it is replaced.
		if (Binding.Source)
		{
			Canvas->BindObjectModel(Binding.ModelName, Binding.Source, Binding.bPollEveryFrame);
		}
	}
}

void UFolioWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	/*
	 * UWidget pushes its own Visibility onto the canvas here, which puts hit testing back on a document
	 * that must not take the mouse. The symptom is the game losing the mouse for good the first time the
	 * viewport's capture goes: a readout that answers a hit test swallows the click that would give the
	 * capture back, so alt-tabbing away is enough to end mouse look until the level is restarted.
	 *
	 * Only the visible case, so a document hidden or collapsed by whatever hosts it stays that way.
	 */
	if (Canvas.IsValid() && !Canvas->IsInteractive() && Canvas->GetVisibility() == EVisibility::Visible)
	{
		Canvas->SetVisibility(EVisibility::HitTestInvisible);
	}
}

void UFolioWidget::ReleaseSlateResources(const bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	// Kept for the next build, unless the widget itself is going.
	if (bKeepDocumentWhenReleased && Canvas.IsValid() && !HasAnyFlags(RF_BeginDestroyed | RF_FinishDestroyed) && !IsUnreachable())
	{
		return;
	}

	if (RevealHandle.IsValid() && FFolioModule::IsAvailable())
	{
		FFolioModule::Get().OnTextRevealed().Remove(RevealHandle);
	}
	RevealHandle.Reset();

	Canvas.Reset();

	for (const FName Name : OwnedTextures)
	{
		Folio::UnregisterTexture(Name);
	}

	OwnedTextures.Reset();
}

void UFolioWidget::LoadDocument(const FString& InDocumentPath)
{
	DocumentPath = InDocumentPath;

	if (Canvas.IsValid())
	{
		Canvas->LoadDocument(InDocumentPath);
	}
}

bool UFolioWidget::IsDocumentLoaded() const
{
	return Canvas.IsValid() && Canvas->GetDocument() != nullptr;
}

bool UFolioWidget::BindViewModel(const FString& ModelName, UObject* Source, const bool bPollEveryFrame)
{
	FOLIO_RML_SCOPE();

	if (ModelName.IsEmpty() || !Source)
	{
		return false;
	}

	// Recorded rather than only applied, so a rebuild - which a designer preview, a re-add to the
	// viewport or a hot reload all cause - puts the same models back.
	const int32 Existing = Bindings.IndexOfByPredicate(
		[&ModelName](const FFolioViewModelBinding& Binding) { return Binding.ModelName.Equals(ModelName, ESearchCase::CaseSensitive); });

	// The same model again changes nothing, so it rebuilds nothing: a screen reused from a CommonUI pool whose owner
	// keeps one model across openings binds it on every opening, and each rebuild was a full document load.
	if (Existing != INDEX_NONE && Bindings[Existing].Source == Source && Bindings[Existing].bPollEveryFrame == bPollEveryFrame)
	{
		return true;
	}

	FFolioViewModelBinding Binding;
	Binding.ModelName = ModelName;
	Binding.Source = Source;
	Binding.bPollEveryFrame = bPollEveryFrame;

	if (Existing != INDEX_NONE)
	{
		Bindings[Existing] = MoveTemp(Binding);
	}
	else
	{
		Bindings.Add(MoveTemp(Binding));
	}

	if (!Canvas.IsValid())
	{
		// The widget has not been built yet, which is the ordinary case from OnInitialized.
		// RebuildWidget applies this before it loads the document.
		return true;
	}

	const bool bDocumentAlreadyUp = Canvas->GetDocument() != nullptr;
	ApplyBindings();

	if (bDocumentAlreadyUp)
	{
		// The document resolved its bindings without this model, and RmlUi gives no way to attach one
		// afterwards. Rebuilding is what makes it visible, and doing it here rather than reporting it
		// means the call does what it says whenever it is made.
		UE_LOG(LogFolio, Log,
			TEXT("BindViewModel('%s') arrived after '%s' had loaded, so the document is being rebuilt. ")
			TEXT("Bind before the document loads to avoid it."),
			*ModelName, *DocumentPath);

		// Loaded afresh rather than hot reloaded: a new model is a new screen (a widget reused from a CommonUI layer
		// pool), so there is no focus or scroll of the old one to put back, and no stylesheet changed on disk.
		Canvas->LoadDocument(DocumentPath);
	}

	return true;
}

namespace FolioWidgetAnimation
{
	/** Property Name's value Value, parsed as a stylesheet would; false if it does not parse. */
	bool Parse(const Rml::String& Name, const FString& Value, Rml::Property& Out)
	{
		Rml::PropertyDictionary Dictionary;
		if (!Rml::StyleSheetSpecification::ParsePropertyDeclaration(Dictionary, Name, Folio::ToRmlString(Value)))
		{
			return false;
		}
		const Rml::PropertyId Id = Rml::StyleSheetSpecification::GetPropertyId(Name);
		const Rml::Property* Parsed = Dictionary.GetProperty(Id);
		if (!Parsed)
		{
			return false;
		}
		Out = *Parsed;
		return true;
	}
}

bool UFolioWidget::LoopElementProperty(const FString& ElementId, const FString& Property, const FString& From, const FString& To, const float MoveSeconds,
	const float HoldSeconds)
{
	FOLIO_RML_SCOPE();

	Rml::ElementDocument* Document = Canvas.IsValid() ? Canvas->GetDocument() : nullptr;
	Rml::Element* Element = Document ? Document->GetElementById(Folio::ToRmlString(ElementId)) : nullptr;
	const Rml::String Name = Folio::ToRmlString(Property);
	Rml::Property Start;
	Rml::Property End;
	if (!Element || !FolioWidgetAnimation::Parse(Name, From, Start) || !FolioWidgetAnimation::Parse(Name, To, End))
	{
		return false;
	}

	// Held at From, moved to To, held there; played forwards and backwards without end, so it holds at both ends.
	const float Hold = FMath::Max(HoldSeconds, 0.01f);
	if (!Element->Animate(Name, Start, Hold, Rml::Tween{}, -1, true, 0.0f, &Start))
	{
		return false;
	}
	Element->AddAnimationKey(Name, End, FMath::Max(MoveSeconds, 0.01f), Rml::Tween(Rml::Tween::Sine, Rml::Tween::InOut));
	Element->AddAnimationKey(Name, End, Hold);
	Canvas->MarkDirty(TEXT("element animation"));
	return true;
}

bool UFolioWidget::StopElementProperty(const FString& ElementId, const FString& Property, const FString& Value)
{
	FOLIO_RML_SCOPE();

	Rml::ElementDocument* Document = Canvas.IsValid() ? Canvas->GetDocument() : nullptr;
	Rml::Element* Element = Document ? Document->GetElementById(Folio::ToRmlString(ElementId)) : nullptr;
	const Rml::String Name = Folio::ToRmlString(Property);
	Rml::Property End;
	if (!Element || !FolioWidgetAnimation::Parse(Name, Value, End))
	{
		return false;
	}

	// An animation of the same property replaces the running one; this one is over in a frame.
	Element->Animate(Name, End, 0.001f, Rml::Tween{}, 1, false, 0.0f, &End);
	Canvas->MarkDirty(TEXT("element animation"));
	return true;
}

bool UFolioWidget::SetElementProperty(const FString& ElementId, const FString& Property, const FString& Value)
{
	FOLIO_RML_SCOPE();

	if (!Canvas.IsValid())
	{
		return false;
	}

	Rml::ElementDocument* Document = Canvas->GetDocument();
	if (!Document)
	{
		return false;
	}

	Rml::Element* Element = Document->GetElementById(Folio::ToRmlString(ElementId));
	if (!Element)
	{
		return false;
	}

	Element->SetProperty(Folio::ToRmlString(Property), Folio::ToRmlString(Value));
	Canvas->MarkDirty(TEXT("element property"));

	return true;
}

Rml::Element* UFolioWidget::ResolveElement(const FString& ElementId) const
{
	if (!Canvas.IsValid())
	{
		return nullptr;
	}

	Rml::ElementDocument* Document = Canvas->GetDocument();
	return Document ? Document->GetElementById(Folio::ToRmlString(ElementId)) : nullptr;
}

bool UFolioWidget::SetElementMarkup(const FString& ElementId, const FString& Markup)
{
	Folio::Text::FElementRichText* Text = Folio::Text::AsRichText(ResolveElement(ElementId));
	if (!Text)
	{
		return false;
	}

	Text->SetMarkup(Folio::ToRmlString(Markup));

	// Play rather than leaving it to the next update: a line handed over while the previous one was
	// still typing would otherwise carry on from where that one had got to.
	Text->Play();

	Canvas->MarkDirty(TEXT("text markup"));
	return true;
}

bool UFolioWidget::SkipElementReveal(const FString& ElementId)
{
	Folio::Text::FElementRichText* Text = Folio::Text::AsRichText(ResolveElement(ElementId));
	if (!Text)
	{
		return false;
	}

	Text->Skip();
	Canvas->MarkDirty(TEXT("text skip"));
	return true;
}

bool UFolioWidget::IsElementRevealing(const FString& ElementId) const
{
	const Folio::Text::FElementRichText* Text = Folio::Text::AsRichText(ResolveElement(ElementId));
	return Text != nullptr && Text->IsRevealing();
}

float UFolioWidget::GetElementRevealDuration(const FString& ElementId) const
{
	const Folio::Text::FElementRichText* Text = Folio::Text::AsRichText(ResolveElement(ElementId));
	return Text ? Text->GetDuration() : 0.f;
}

void UFolioWidget::HandleTextRevealed(Rml::Element* Element)
{
	// Every widget in the process hears every line, so the one that owns this element is the only
	// one that reports it.
	if (!Element || !Canvas.IsValid() || Element->GetOwnerDocument() != Canvas->GetDocument())
	{
		return;
	}

	OnTextRevealed.Broadcast(Folio::ToFString(Element->GetId()));
}

void UFolioWidget::RegisterTexture(const FName Name, UTexture* Texture)
{
	if (Name.IsNone())
	{
		return;
	}

	Folio::RegisterTexture(Name, Texture);
	OwnedTextures.Add(Name);
}

void UFolioWidget::UnregisterTexture(const FName Name)
{
	Folio::UnregisterTexture(Name);
	OwnedTextures.Remove(Name);
}

void UFolioWidget::ApplyScale()
{
	if (Canvas.IsValid())
	{
		Canvas->SetScale(ScaleFollow, Scale, MinScale, MaxScale);
		Canvas->SetSupersample(Supersample);
	}
}

void UFolioWidget::SetInteractive(const bool bInInteractive)
{
	bInteractive = bInInteractive;

	if (Canvas.IsValid())
	{
		Canvas->SetInteractive(bInInteractive);
	}
}

void UFolioWidget::SetPassThroughEmptySpace(const bool bInPassThrough)
{
	bPassThroughEmptySpace = bInPassThrough;

	if (Canvas.IsValid())
	{
		Canvas->SetPassThroughEmptySpace(bInPassThrough);
	}
}

void UFolioWidget::ClaimKey(const FKey Key)
{
	ClaimedKeys.AddUnique(Key);

	if (Canvas.IsValid())
	{
		Canvas->ClaimKey(Key);
	}
}

void UFolioWidget::ReleaseKey(const FKey Key)
{
	ClaimedKeys.Remove(Key);

	if (Canvas.IsValid())
	{
		Canvas->ReleaseKey(Key);
	}
}

void UFolioWidget::SetDesiredSize(const FVector2D InDesiredSize)
{
	DesiredSize = InDesiredSize;

	if (Canvas.IsValid())
	{
		Canvas->SetDesiredSize(DesiredSize);
	}
}

void UFolioWidget::SetSizeToContent(const bool bInSizeToContent, const float InMaxContentWidth)
{
	bSizeToContent = bInSizeToContent;
	MaxContentWidth = FMath::Max(0.0f, InMaxContentWidth);

	if (Canvas.IsValid())
	{
		Canvas->SetSizeToContent(bSizeToContent, MaxContentWidth);
	}
}

bool UFolioWidget::GetElementRect(const FString& ElementId, FVector2D& TopLeft, FVector2D& RectSize) const
{
	TopLeft = FVector2D::ZeroVector;
	RectSize = FVector2D::ZeroVector;

	FVector2D AbsoluteTopLeft;
	FVector2D AbsoluteSize;
	if (!Canvas.IsValid() || !Canvas->GetElementAbsoluteRect(ElementId, AbsoluteTopLeft, AbsoluteSize))
	{
		return false;
	}

	FVector2D ViewportTopLeft;
	FVector2D ViewportBottomRight;
	FVector2D Unused;
	USlateBlueprintLibrary::AbsoluteToViewport(this, AbsoluteTopLeft, ViewportTopLeft, Unused);
	USlateBlueprintLibrary::AbsoluteToViewport(this, AbsoluteTopLeft + AbsoluteSize, ViewportBottomRight, Unused);

	TopLeft = ViewportTopLeft;
	RectSize = ViewportBottomRight - ViewportTopLeft;
	return true;
}

bool UFolioWidget::ScrollElement(const FString& ElementId, const float Fraction)
{
	FOLIO_RML_SCOPE();

	Rml::ElementDocument* Document = Canvas.IsValid() ? Canvas->GetDocument() : nullptr;
	if (!Document)
	{
		return false;
	}

	Rml::Element* Element = Document->GetElementById(Folio::ToRmlString(ElementId));
	if (!Element)
	{
		return false;
	}

	const float Range = Element->GetScrollHeight() - Element->GetClientHeight();
	Element->SetScrollTop(FMath::Clamp(Fraction, 0.0f, 1.0f) * FMath::Max(Range, 0.0f));

	return true;
}

bool UFolioWidget::FocusElement(const FString& ElementId, const bool bVisible)
{
	FOLIO_RML_SCOPE();

	if (!Canvas.IsValid())
	{
		return false;
	}

	Rml::ElementDocument* Document = Canvas->GetDocument();
	if (!Document)
	{
		return false;
	}

	Rml::Element* Element = Document->GetElementById(Folio::ToRmlString(ElementId));
	return Element && Element->Focus(bVisible);
}

bool UFolioWidget::GetTextSelection(const FString& ElementId, int32& Start, int32& End) const
{
	Rml::ElementDocument* Document = Canvas.IsValid() ? Canvas->GetDocument() : nullptr;
	return Document && Folio::GetTextSelection(Document->GetElementById(Folio::ToRmlString(ElementId)), Start, End);
}

bool UFolioWidget::SetTextSelection(const FString& ElementId, const int32 Start, const int32 End)
{
	Rml::ElementDocument* Document = Canvas.IsValid() ? Canvas->GetDocument() : nullptr;
	return Document && Folio::SetTextSelection(Document->GetElementById(Folio::ToRmlString(ElementId)), Start, End);
}

void UFolioWidget::TakeFocus()
{
	if (Canvas.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocus(Canvas, EFocusCause::SetDirectly);
	}
}

void UFolioWidget::SetKeepFocus(const bool bKeepFocus)
{
	if (Canvas.IsValid())
	{
		Canvas->SetKeepFocus(bKeepFocus);
	}
}

#if WITH_EDITOR
const FText UFolioWidget::GetPaletteCategory()
{
	return LOCTEXT("FolioPaletteCategory", "Folio");
}
#endif

#undef LOCTEXT_NAMESPACE

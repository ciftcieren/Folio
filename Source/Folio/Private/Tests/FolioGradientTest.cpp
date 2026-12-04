#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioGradient.h"

/**
 * A stylesheet draws a hairline as a hard-stopped linear gradient: linear-gradient(90deg, colour 1px,
 * transparent 1px). The preview tool and Studio evaluate it per pixel, so it is one crisp pixel; the
 * engine bakes it into a texture first, and that bake has to come out the same. It did not when the
 * texture was capped at 256 texels (a 520 px row stretched each texel over two pixels) and sampled the
 * box's corners rather than its texels' centres (a hard stop blended into its neighbour).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFolioGradientHairlineTest, "Folio.Gradient.HairlineStaysCrisp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
	/** linear-gradient along Axis over a box Length long: colour up to Width pixels, transparent after. */
	Folio::FGradient Hairline(const FVector2f Axis, const float Length, const float Width)
	{
		Folio::FGradient Gradient;
		Gradient.Type = Folio::FGradient::EType::Linear;
		Gradient.P1 = Axis * Length;
		Gradient.StopColours = { FColor(242, 108, 79, 255), FColor(0, 0, 0, 0) };
		Gradient.StopPositions = { Width / Length, Width / Length };
		return Gradient;
	}

	int32 AlphaAt(const TArray<uint8>& Bgra, const int32 Texel)
	{
		return Bgra[Texel * 4 + 3];
	}
}

bool FFolioGradientHairlineTest::RunTest(const FString&)
{
	// A left edge line on a setting row 520 px wide and 27 px tall.
	{
		const FVector2f Box(520.0f, 27.0f);
		const Folio::FGradient Gradient = Hairline(FVector2f(1.0f, 0.0f), Box.X, 1.0f);
		const FIntPoint Size = Folio::GradientTextureSize(Gradient, Box);
		TestTrue(TEXT("A horizontal axis gradient bakes one texel per pixel across"), Size == FIntPoint(520, 1));

		TArray<uint8> Bgra;
		Folio::RasterizeGradient(Gradient, Box, Size, Bgra);
		TestEqual(TEXT("The line's pixel is solid"), AlphaAt(Bgra, 0), 255);
		TestEqual(TEXT("The next pixel is clear"), AlphaAt(Bgra, 1), 0);
	}

	// The top edge of a selected tile: 2 px of accent over a box 74 px tall.
	{
		const FVector2f Box(74.0f, 74.0f);
		const Folio::FGradient Gradient = Hairline(FVector2f(0.0f, 1.0f), Box.Y, 2.0f);
		const FIntPoint Size = Folio::GradientTextureSize(Gradient, Box);
		TestTrue(TEXT("A vertical axis gradient bakes one texel per pixel down"), Size == FIntPoint(1, 74));

		TArray<uint8> Bgra;
		Folio::RasterizeGradient(Gradient, Box, Size, Bgra);
		TestEqual(TEXT("Both line pixels are solid (first)"), AlphaAt(Bgra, 0), 255);
		TestEqual(TEXT("Both line pixels are solid (second)"), AlphaAt(Bgra, 1), 255);
		TestEqual(TEXT("The pixel after the line is clear"), AlphaAt(Bgra, 2), 0);
	}

	// The right edge line of a row whose width is fractional (dp layout): the line covers the last pixel the
	// box draws. The texture is one texel per pixel from the box's left edge, so that pixel reads the
	// texel at its centre unblended.
	{
		const FVector2f Box(520.4f, 27.0f);
		Folio::FGradient Gradient = Hairline(FVector2f(-1.0f, 0.0f), Box.X, 1.0f);
		Gradient.P0 = FVector2f(Box.X, 0.0f);
		Gradient.P1 = FVector2f(0.0f, 0.0f);
		const FIntPoint Size = Folio::GradientTextureSize(Gradient, Box);
		const FVector2f Extent = Folio::GradientTextureExtent(Size, Box);
		TestTrue(TEXT("A texel is one pixel wide"), Size == FIntPoint(521, 1) && Extent.X == 521.0f);

		TArray<uint8> Bgra;
		Folio::RasterizeGradient(Gradient, Box, Size, Bgra);
		// Pixel 519 is the last whose centre (519.5) is inside the box; the line covers 519.4 to 520.4.
		const float Texel = 519.5f / Extent.X * Size.X - 0.5f;
		TestEqual(TEXT("The last drawn pixel samples a texel centre"), Texel, 519.0f);
		TestEqual(TEXT("The last drawn pixel is the solid line"), AlphaAt(Bgra, 519), 255);
		TestEqual(TEXT("The pixel before it is clear"), AlphaAt(Bgra, 518), 0);
	}

	// A diagonal changes in both directions: still capped, as a smooth fill needs no more.
	{
		const FVector2f Box(1920.0f, 1080.0f);
		const Folio::FGradient Gradient = Hairline(FVector2f(1.0f, 1.0f).GetSafeNormal(), Box.Size(), 1.0f);
		TestTrue(TEXT("A diagonal gradient stays capped"), Folio::GradientTextureSize(Gradient, Box) == FIntPoint(256, 256));
	}

	return true;
}

#endif

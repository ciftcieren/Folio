#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FolioCore/FolioGradient.h"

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
	Folio::FGradient Hairline(const Rml::Vector2f Axis, const float Length, const float Width)
	{
		Folio::FGradient Gradient;
		Gradient.Type = Folio::FGradient::EType::Linear;
		Gradient.P1 = Axis * Length;
		Gradient.StopColours = { Rml::ColourbPremultiplied(242, 108, 79, 255), Rml::ColourbPremultiplied(0, 0, 0, 0) };
		Gradient.StopPositions = { Width / Length, Width / Length };
		return Gradient;
	}

	std::vector<unsigned char> Bake(const Folio::FGradient& Gradient, const Rml::Vector2f Box, const Rml::Vector2i Size)
	{
		std::vector<unsigned char> Bgra;
		Folio::RasterizeGradient(Gradient, Rml::Vector2f(0.0f, 0.0f), Box, Size.x, Size.y, Folio::EGradientPixels::Bgra, Bgra);
		return Bgra;
	}

	int32 AlphaAt(const std::vector<unsigned char>& Bgra, const int32 Texel)
	{
		return Bgra[size_t(Texel) * 4 + 3];
	}
}

bool FFolioGradientHairlineTest::RunTest(const FString&)
{
	// A left edge line on a setting row 520 px wide and 27 px tall.
	{
		const Rml::Vector2f Box(520.0f, 27.0f);
		const Folio::FGradient Gradient = Hairline(Rml::Vector2f(1.0f, 0.0f), Box.x, 1.0f);
		const Rml::Vector2i Size = Folio::GradientTextureSize(Gradient, Box);
		TestTrue(TEXT("A horizontal axis gradient bakes one texel per pixel across"), Size == Rml::Vector2i(520, 1));

		const std::vector<unsigned char> Bgra = Bake(Gradient, Box, Size);
		TestEqual(TEXT("The line's pixel is solid"), AlphaAt(Bgra, 0), 255);
		TestEqual(TEXT("The next pixel is clear"), AlphaAt(Bgra, 1), 0);
	}

	// The top edge of a selected tile: 2 px of accent over a box 74 px tall.
	{
		const Rml::Vector2f Box(74.0f, 74.0f);
		const Folio::FGradient Gradient = Hairline(Rml::Vector2f(0.0f, 1.0f), Box.y, 2.0f);
		const Rml::Vector2i Size = Folio::GradientTextureSize(Gradient, Box);
		TestTrue(TEXT("A vertical axis gradient bakes one texel per pixel down"), Size == Rml::Vector2i(1, 74));

		const std::vector<unsigned char> Bgra = Bake(Gradient, Box, Size);
		TestEqual(TEXT("Both line pixels are solid (first)"), AlphaAt(Bgra, 0), 255);
		TestEqual(TEXT("Both line pixels are solid (second)"), AlphaAt(Bgra, 1), 255);
		TestEqual(TEXT("The pixel after the line is clear"), AlphaAt(Bgra, 2), 0);
	}

	// The right edge line of a row whose width is fractional (dp layout): the line covers the last pixel the
	// box draws. The texture is one texel per pixel from the box's left edge, so that pixel reads the
	// texel at its centre unblended.
	{
		const Rml::Vector2f Box(520.4f, 27.0f);
		Folio::FGradient Gradient = Hairline(Rml::Vector2f(-1.0f, 0.0f), Box.x, 1.0f);
		Gradient.P0 = Rml::Vector2f(Box.x, 0.0f);
		Gradient.P1 = Rml::Vector2f(0.0f, 0.0f);
		const Rml::Vector2i Size = Folio::GradientTextureSize(Gradient, Box);
		const Rml::Vector2f Extent = Folio::GradientTextureExtent(Size, Box);
		TestTrue(TEXT("A texel is one pixel wide"), Size == Rml::Vector2i(521, 1) && Extent.x == 521.0f);

		const std::vector<unsigned char> Bgra = Bake(Gradient, Box, Size);
		// Pixel 519 is the last whose centre (519.5) is inside the box; the line covers 519.4 to 520.4.
		const float Texel = 519.5f / Extent.x * float(Size.x) - 0.5f;
		TestEqual(TEXT("The last drawn pixel samples a texel centre"), Texel, 519.0f);
		TestEqual(TEXT("The last drawn pixel is the solid line"), AlphaAt(Bgra, 519), 255);
		TestEqual(TEXT("The pixel before it is clear"), AlphaAt(Bgra, 518), 0);
	}

	// A diagonal changes in both directions: still capped, as a smooth fill needs no more. A repeating one is
	// capped higher, as upstream's bake was (its stripes can be a pixel wide).
	{
		const Rml::Vector2f Box(1920.0f, 1080.0f);
		Folio::FGradient Gradient = Hairline(Rml::Vector2f(0.70710678f, 0.70710678f), Box.Magnitude(), 1.0f);
		TestTrue(TEXT("A diagonal gradient stays capped"), Folio::GradientTextureSize(Gradient, Box) == Rml::Vector2i(256, 256));
		Gradient.bRepeating = true;
		TestTrue(TEXT("A repeating diagonal gradient is capped at 2048"), Folio::GradientTextureSize(Gradient, Box) == Rml::Vector2i(1920, 1080));
	}

	return true;
}

#endif

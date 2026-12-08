#pragma once

#include "FolioCore/FolioCoreAPI.h"

#include <RmlUi/Core/Types.h>

#include <cstdint>
#include <vector>

/**
 * Gradient decorators, baked into textures.
 *
 * RmlUi expresses every gradient as a compiled shader, which normally means a fragment shader
 * per gradient type. A renderer with no seam for that (Slate's MakeCustomVerts, or an engine's
 * canvas API) does not need one: a gradient is a pure function of position, so evaluating it once
 * into a small texture and sampling that gives the same picture with no shader plumbing at all.
 *
 * The geometry's texture coordinates arrive as pixel offsets inside the element's box rather
 * than as normalised UVs, which is what makes this work: the same coordinate space the shader
 * parameters are expressed in.
 */
namespace Folio
{
	/** The parameters RmlUi hands to CompileShader, in the form the evaluator needs. */
	struct FGradient
	{
		enum class EType : std::uint8_t { Linear, Radial, Conic };

		EType Type = EType::Linear;
		bool bRepeating = false;

		/** Linear: the gradient line. Radial and conic: centre, radius or angle. */
		Rml::Vector2f P0 = Rml::Vector2f(0.0f, 0.0f);
		Rml::Vector2f P1 = Rml::Vector2f(0.0f, 0.0f);
		Rml::Vector2f Centre = Rml::Vector2f(0.0f, 0.0f);
		Rml::Vector2f Radius = Rml::Vector2f(1.0f, 1.0f);
		float Length = 1.0f;
		float Angle = 0.0f;

		/** Premultiplied, as RmlUi hands them over. */
		std::vector<Rml::ColourbPremultiplied> StopColours;
		std::vector<float> StopPositions;

		bool IsValid() const { return !StopColours.empty(); }
	};

	/** The byte order RasterizeGradient writes. */
	enum class EGradientPixels : std::uint8_t { Rgba, Bgra };

	/** Reads a gradient out of the dictionary RmlUi passes to CompileShader. */
	FOLIOCORE_API bool ParseGradient(const Rml::String& Name, const Rml::Dictionary& Parameters, FGradient& OutGradient);

	/**
	 * The texture a gradient over a box of BoxSize pixels is baked into.
	 *
	 * A linear gradient along an axis (to right, to bottom, 90deg, 180deg, ...) changes along that
	 * axis only, so it bakes one texel thick and one texel per pixel along it: a hard stop - the
	 * 1 px edge line a stylesheet draws with linear-gradient(90deg, colour 1px, transparent 1px) -
	 * stays a crisp pixel on a box of any length, as the per-pixel shader in the preview tool and
	 * Studio draws it, for a few kilobytes. Anything else changes in both directions and is capped:
	 * a modest texture stretched over a large box is indistinguishable from one evaluated per
	 * pixel, and a full-screen background does not allocate a full-screen texture. A repeating
	 * gradient is not smooth (its stripes can be a pixel wide), so its cap is higher.
	 */
	FOLIOCORE_API Rml::Vector2i GradientTextureSize(const FGradient& Gradient, Rml::Vector2f BoxSize);

	/**
	 * The pixels of the box a baked texture spans on each axis: the texture coordinate is the box
	 * pixel offset divided by this. Where the texture has one texel per pixel (its size is the box
	 * size rounded up), a texel is exactly one pixel, so a pixel-aligned box reads every texel
	 * unblended from its first pixel to its last; the texture runs past a fractional box's far edge,
	 * which is never drawn. Stretching it over the fractional box instead made each texel slightly
	 * smaller than a pixel, and the drift blended the far edge's line across two pixels. Elsewhere
	 * the texture spans the box.
	 */
	FOLIOCORE_API Rml::Vector2f GradientTextureExtent(Rml::Vector2i TextureSize, Rml::Vector2f BoxSize);

	/**
	 * Evaluates the gradient over a box of the given size, its corner at BoxOrigin in the gradient's own
	 * space, into premultiplied pixels: one sample at the centre of each texel's span
	 * (GradientTextureExtent), where a bilinear sampler reads the texel back. Sampling the box's corners
	 * instead put every texel up to one texel off what it is drawn over, which smeared a hard stop over two
	 * pixels.
	 */
	FOLIOCORE_API void RasterizeGradient(const FGradient& Gradient, Rml::Vector2f BoxOrigin, Rml::Vector2f BoxSize,
		int TextureWidth, int TextureHeight, EGradientPixels Order, std::vector<unsigned char>& OutPixels);
}

#pragma once

#include "FolioRmlUi.h"

/**
 * Gradient decorators, baked into textures.
 *
 * RmlUi expresses every gradient as a compiled shader, which normally means a fragment shader
 * per gradient type. Slate has no seam for that through MakeCustomVerts, and it does not need
 * one: a gradient is a pure function of position, so evaluating it once into a small texture
 * and sampling that gives the same picture with no shader plumbing at all.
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
		enum class EType : uint8 { Linear, Radial, Conic };

		EType Type = EType::Linear;
		bool bRepeating = false;

		/** Linear: the gradient line. Radial and conic: centre, radius or angle. */
		FVector2f P0 = FVector2f::ZeroVector;
		FVector2f P1 = FVector2f::ZeroVector;
		FVector2f Centre = FVector2f::ZeroVector;
		FVector2f Radius = FVector2f(1.0f, 1.0f);
		float Length = 1.0f;
		float Angle = 0.0f;

		TArray<FColor> StopColours;
		TArray<float> StopPositions;

		bool IsValid() const { return StopColours.Num() >= 1; }
	};

	/** Reads a gradient out of the dictionary RmlUi passes to CompileShader. */
	bool ParseGradient(const Rml::String& Name, const Rml::Dictionary& Parameters, FGradient& OutGradient);

	/**
	 * The texture a gradient over a box of BoxSize pixels is baked into.
	 *
	 * A linear gradient along an axis (to right, to bottom, 90deg, 180deg, ...) changes along that
	 * axis only, so it bakes one texel thick and one texel per pixel along it: a hard stop - the
	 * 1 px edge line a stylesheet draws with linear-gradient(90deg, colour 1px, transparent 1px) -
	 * stays a crisp pixel on a box of any length, as the per-pixel shader in the preview tool and
	 * Studio draws it, for a few kilobytes. Anything else changes in both directions and is capped:
	 * a modest texture stretched over a large box is indistinguishable from one evaluated per
	 * pixel, and a full-screen background does not allocate a full-screen texture.
	 */
	FIntPoint GradientTextureSize(const FGradient& Gradient, FVector2f BoxSize);

	/**
	 * The pixels of the box a baked texture spans on each axis: the texture coordinate is the box
	 * pixel offset divided by this. Where the texture has one texel per pixel (its size is the box
	 * size rounded up), a texel is exactly one pixel, so a pixel-aligned box reads every texel
	 * unblended from its first pixel to its last; the texture runs past a fractional box's far edge,
	 * which is never drawn. Stretching it over the fractional box instead made each texel slightly
	 * smaller than a pixel, and the drift blended the far edge's line across two pixels. Elsewhere
	 * the texture spans the box.
	 */
	FVector2f GradientTextureExtent(FIntPoint TextureSize, FVector2f BoxSize);

	/**
	 * Evaluates the gradient over a box of the given size into premultiplied BGRA, one sample at the
	 * centre of each texel's span (GradientTextureExtent): where a bilinear sampler reads the texel back.
	 */
	void RasterizeGradient(const FGradient& Gradient, FVector2f BoxSize, FIntPoint TextureSize,
		TArray<uint8>& OutBgra);
}

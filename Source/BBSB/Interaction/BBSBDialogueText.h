#pragma once

#include "CoreMinimal.h"

class FSlateFontMeasure;
struct FSlateFontInfo;

struct FBBSBDialogueGlyph
{
 int32 Start;
 int32 End;
 int32 Order;
 float X;
};

struct FBBSBDialogueRow
{
 FString Text;
 TArray<FBBSBDialogueGlyph> Glyphs;
};

/** One dialogue turn, with a stable layout for both typing and settled text. */
class FBBSBDialogueText
{
public:
 void SetText(const FString& Text);
 void Restart(const FString& Text);
 void Tick(float DeltaSeconds) { Elapsed += FMath::Max(0.f, DeltaSeconds); }
 void Complete() { bCompletedByInput = true; }
 bool IsComplete(float GlyphsPerSecond) const;
 FString RevealedText(float GlyphsPerSecond) const;
 float GlyphAge(int32 Order, float GlyphsPerSecond) const;
 const TArray<FBBSBDialogueRow>& Layout(FSlateFontMeasure& Measure, const FSlateFontInfo& Font, float MaxWidth);

private:
 struct FCluster
 {
  int32 Start;
  int32 End;
  int32 Order;
 };

 FString Source;
 TArray<FCluster> Clusters;
 TArray<FBBSBDialogueRow> Rows;
 int32 VisibleClusterCount = 0;
 float Elapsed = 0.f;
 float LayoutWidth = 0.f;
 float LayoutFontSize = 0.f;
 bool bCompletedByInput = false;
};

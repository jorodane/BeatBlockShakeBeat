#include "Interaction/BBSBDialogueText.h"

#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Internationalization/BreakIterator.h"
#include "Internationalization/IBreakIterator.h"

void FBBSBDialogueText::SetText(const FString& Text)
{
 if (Source == Text) return;
 Source = Text;
 Clusters.Reset();
 Rows.Reset();
 VisibleClusterCount = 0;
 const auto Iterator = FBreakIterator::CreateCharacterBoundaryIterator();
 Iterator->SetStringRef(Source);
 int32 Start = Iterator->ResetToBeginning();
 for (int32 End = Iterator->MoveToNext(); End != INDEX_NONE; End = Iterator->MoveToNext())
 {
  const int32 Order = FChar::IsWhitespace(Source[Start]) ? INDEX_NONE : VisibleClusterCount++;
  Clusters.Add({Start, End, Order});
  Start = End;
 }
}

void FBBSBDialogueText::Restart(const FString& Text)
{
 SetText(Text);
 Elapsed = 0.f;
 bCompletedByInput = false;
}

float FBBSBDialogueText::GlyphAge(int32 Order, float GlyphsPerSecond) const
{
 return bCompletedByInput || GlyphsPerSecond == MAX_flt ? MAX_flt : Elapsed - float(Order + 1) / FMath::Max(1.f, GlyphsPerSecond);
}

bool FBBSBDialogueText::IsComplete(float GlyphsPerSecond) const
{
 return VisibleClusterCount == 0 || GlyphAge(VisibleClusterCount - 1, GlyphsPerSecond) >= 0.f;
}

FString FBBSBDialogueText::RevealedText(float GlyphsPerSecond) const
{
 for (const auto& Cluster : Clusters)
  if (Cluster.Order != INDEX_NONE && GlyphAge(Cluster.Order, GlyphsPerSecond) < 0.f)
   return Source.Left(Cluster.Start);
 return Source;
}

const TArray<FBBSBDialogueRow>& FBBSBDialogueText::Layout(FSlateFontMeasure& Measure, const FSlateFontInfo& Font, float MaxWidth)
{
 if (!Rows.IsEmpty() && FMath::IsNearlyEqual(MaxWidth, LayoutWidth) && Font.Size == LayoutFontSize) return Rows;
 Rows.Reset();
 Rows.AddDefaulted();
 LayoutWidth = MaxWidth;
 LayoutFontSize = Font.Size;
 for (const auto& Cluster : Clusters)
 {
  const TCHAR First = Source[Cluster.Start];
  if (First == '\r' || First == '\n')
  {
   // ICU groups a CR/LF pair into one cluster.
   Rows.AddDefaulted();
   continue;
  }
  const FString Text = Source.Mid(Cluster.Start, Cluster.End - Cluster.Start);
  if (!Rows.Last().Text.IsEmpty() && Measure.Measure(Rows.Last().Text + Text, Font).X > MaxWidth)
   Rows.AddDefaulted();
  auto& Row = Rows.Last();
  if (Row.Text.IsEmpty() && Cluster.Order == INDEX_NONE) continue;
  const int32 Begin = Row.Text.Len();
  const float X = Begin ? float(Measure.Measure(Row.Text, Font).X) : 0.f;
  Row.Text += Text;
  if (Cluster.Order != INDEX_NONE)
   Row.Glyphs.Add({Begin, Row.Text.Len(), Cluster.Order, X});
 }
 return Rows;
}

// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module;

#include <cassert>

module pragma.string.formatted_text;

import :line;

using namespace pragma::string;

PFormattedTextLine FormattedTextLine::Create(FormattedText &text, const std::string &line) { return PFormattedTextLine {new FormattedTextLine {text, line}}; }
FormattedTextLine::~FormattedTextLine()
{
	for(auto &hAnchorPoint : m_anchorPoints) {
		if(hAnchorPoint.IsValid())
			hAnchorPoint.Remove();
	}
	m_anchorPoints.clear();
}
FormattedTextLine::FormattedTextLine(FormattedText &text, const std::string &line) : m_text {text}
{
	if(line.empty())
		return;
	m_unformattedLine = line;
	m_bDirty = true;
}
void FormattedTextLine::Initialize(LineIndex lineIndex)
{
	m_lineIndex = lineIndex;
	m_startAnchorPoint = AnchorPoint::Create<LineStartAnchorPoint>(*this);
}
void FormattedTextLine::SetIndex(LineIndex lineIndex) { m_lineIndex = lineIndex; }
LineIndex FormattedTextLine::GetIndex() const { return m_lineIndex; }
void FormattedTextLine::DetachAnchorPoint(const AnchorPoint &anchorPoint)
{
	auto it = std::find_if(m_anchorPoints.begin(), m_anchorPoints.end(), [&anchorPoint](const util::TWeakSharedHandle<AnchorPoint> &hAnchorPoint) { return hAnchorPoint.Get() == &anchorPoint; });
	if(it == m_anchorPoints.end())
		return;
	m_anchorPoints.erase(it);
}
void FormattedTextLine::AttachAnchorPoint(AnchorPoint &anchorPoint)
{
	auto it = std::find_if(m_anchorPoints.begin(), m_anchorPoints.end(), [&anchorPoint](const util::TWeakSharedHandle<AnchorPoint> &hAnchorPoint) { return hAnchorPoint.Get() == &anchorPoint; });
	m_anchorPoints.push_back(pragma::util::TWeakSharedHandle<AnchorPoint> {anchorPoint.GetHandle()});
}

const TextLine &FormattedTextLine::GetFormattedLine() const { return const_cast<FormattedTextLine *>(this)->GetFormattedLine(); }
TextLine &FormattedTextLine::GetFormattedLine()
{
	Format();
	return m_formattedLine;
}

const TextLine &FormattedTextLine::GetUnformattedLine() const { return const_cast<FormattedTextLine *>(this)->GetUnformattedLine(); }
TextLine &FormattedTextLine::GetUnformattedLine() { return m_unformattedLine; }

const std::vector<pragma::util::TSharedHandle<TextTagComponent>> &FormattedTextLine::GetTagComponents() const { return const_cast<FormattedTextLine *>(this)->GetTagComponents(); }
std::vector<pragma::util::TSharedHandle<TextTagComponent>> &FormattedTextLine::GetTagComponents() { return m_tagComponents; }
const std::vector<pragma::util::TWeakSharedHandle<AnchorPoint>> &FormattedTextLine::GetAnchorPoints() const { return const_cast<FormattedTextLine *>(this)->GetAnchorPoints(); }
std::vector<pragma::util::TWeakSharedHandle<AnchorPoint>> &FormattedTextLine::GetAnchorPoints() { return m_anchorPoints; }
const LineStartAnchorPoint &FormattedTextLine::GetStartAnchorPoint() const { return const_cast<FormattedTextLine *>(this)->GetStartAnchorPoint(); }
LineStartAnchorPoint &FormattedTextLine::GetStartAnchorPoint() { return static_cast<LineStartAnchorPoint &>(*m_startAnchorPoint); }

bool FormattedTextLine::IsEmpty() const { return m_unformattedLine.GetLength() == 0; }
TextOffset FormattedTextLine::GetFormattedStartOffset() const { return m_formattedStartOffset; }
TextOffset FormattedTextLine::GetStartOffset() const { return m_startAnchorPoint->GetTextCharOffset(); }
TextOffset FormattedTextLine::GetEndOffset() const
{
	if(IsEmpty())
		throw std::logic_error("Empty line cannot have an end offset!");
	return GetStartOffset() + m_unformattedLine.GetLength() - 1;
}
TextOffset FormattedTextLine::GetAbsEndOffset() const { return GetStartOffset() + (GetAbsLength() - 1); }
TextLength FormattedTextLine::GetAbsLength() const { return m_unformattedLine.GetAbsLength(); }
TextLength FormattedTextLine::GetLength() const { return m_unformattedLine.GetLength(); }
TextLength FormattedTextLine::GetAbsFormattedLength() const { return m_formattedLine.GetAbsLength(); }
TextLength FormattedTextLine::GetFormattedLength() const { return m_formattedLine.GetLength(); }
std::optional<CharOffset> FormattedTextLine::GetRelativeOffset(TextOffset offset) const
{
	if(offset == END_OF_TEXT)
		return GetAbsEndOffset();
	if(IsInRange(offset) == false)
		return {};
	return offset - GetStartOffset();
}
bool FormattedTextLine::IsInRange(TextOffset offset, TextLength len) const
{
	auto startOffset = GetStartOffset();
	auto endOffset = GetAbsEndOffset();
	return len > 0 && offset >= startOffset && (offset + len - 1) <= endOffset;
}
std::optional<char> FormattedTextLine::GetChar(CharOffset offset) const { return m_unformattedLine.GetChar(offset); }

CharOffset FormattedTextLine::AppendString(const Utf8StringView &str)
{
	auto charOffset = GetLength();
	auto success = InsertString(str, charOffset);
	assert(success);
	return charOffset;
}
std::optional<CharOffset> FormattedTextLine::InsertString(const Utf8StringView &str, CharOffset charOffset)
{
	if(charOffset == LAST_CHAR)
		charOffset = GetLength();
	auto lenLine = GetAbsLength();
	auto result = m_unformattedLine.InsertString(str, charOffset);
	if(result == false)
		return {};
	ShiftAnchors(charOffset, UNTIL_THE_END, static_cast<ShiftOffset>(str.length()), lenLine);

	m_bDirty = true;
	return charOffset;
}

Utf8StringView FormattedTextLine::Substr(CharOffset offset, TextLength len) const { return m_unformattedLine.Substr(offset, len); }

void FormattedTextLine::ShiftAnchors(CharOffset startOffset, TextLength len, ShiftOffset shiftAmount, TextLength oldLineLen)
{
	if(startOffset >= oldLineLen)
		return;
	if(len == UNTIL_THE_END || (startOffset + len) > oldLineLen)
		len = oldLineLen - startOffset;

	auto &startAnchorPoint = GetStartAnchorPoint();
	startOffset += startAnchorPoint.GetTextCharOffset();
	auto endOffset = startOffset + len - 1;
	auto endOffsetLine = startAnchorPoint.GetTextCharOffset() + oldLineLen - 1;
	auto &childAnchors = startAnchorPoint.GetChildren();
	for(auto &hChild : childAnchors) {
		if(hChild.IsExpired() || hChild.Get() == m_startAnchorPoint.Get())
			continue;
		auto *childAnchor = hChild.Get();
		if(childAnchor->IsInRange(startOffset, len)) {
			if(childAnchor->ShouldAllowOutOfBounds() == false)
				hChild.Remove();
			continue;
		}
		auto childAnchorOffset = childAnchor->GetTextCharOffset();
		if(childAnchorOffset > endOffset && childAnchorOffset <= endOffsetLine)
			childAnchor->ShiftByOffset(shiftAmount);
	}
	auto *nextLineAnchorPoint = startAnchorPoint.GetNextLineAnchorStartPoint();
	if(nextLineAnchorPoint)
		nextLineAnchorPoint->ShiftByOffset(shiftAmount);
}

std::optional<TextLength> FormattedTextLine::Erase(CharOffset startOffset, TextLength len, Utf8String *outErasedString)
{
	auto lenLine = GetAbsLength();
	auto numErased = m_unformattedLine.Erase(startOffset, len, outErasedString);
	if(numErased.has_value() == false)
		return false;
	// Update anchor offsets
	len = *numErased;
	ShiftAnchors(startOffset, len, -static_cast<ShiftOffset>(len), lenLine);

	m_bDirty = true;
	return len;
}

std::vector<pragma::util::TSharedHandle<AnchorPoint>> FormattedTextLine::DetachAnchorPoints(CharOffset startOffset, TextLength len)
{
	if(len == UNTIL_THE_END)
		len = GetAbsLength() - startOffset;
	std::vector<util::TSharedHandle<AnchorPoint>> anchorPointsInRange {};
	startOffset += GetStartOffset();
	for(auto &hChild : GetStartAnchorPoint().GetChildren()) {
		if(hChild.IsValid() == false || hChild->IsValid() == false || hChild->IsInRange(startOffset, len) == false)
			continue;
		anchorPointsInRange.push_back(util::claim_shared_handle_ownership(hChild));
		hChild->ClearLine();
		hChild->ClearParent();
	}
	return anchorPointsInRange;
}

void FormattedTextLine::AttachAnchorPoints(std::vector<util::TSharedHandle<AnchorPoint>> &anchorPoints, ShiftOffset shiftOffset)
{
	for(auto &pAnchorPoint : anchorPoints) {
		pAnchorPoint->SetParent(GetStartAnchorPoint());
		pAnchorPoint->SetLine(*this);
		pAnchorPoint->SetOffset(pAnchorPoint->GetTextCharOffset() + shiftOffset);
	}
}

bool FormattedTextLine::Move(CharOffset startOffset, TextLength len, FormattedTextLine &moveTarget, CharOffset targetCharOffset)
{
	// Temporarily remove all anchor points within the move range from this line
	auto anchorPointsInMoveRange = DetachAnchorPoints(startOffset, len);

	Utf8String erasedString;
	if(Erase(startOffset, len, &erasedString) == false || moveTarget.InsertString(erasedString, targetCharOffset) == false)
		return false;
	// Add the removed anchor points to the target line and update their offsets accordingly
	moveTarget.AttachAnchorPoints(anchorPointsInMoveRange, static_cast<ShiftOffset>(moveTarget.GetStartOffset() + targetCharOffset) - static_cast<ShiftOffset>(GetStartOffset() + startOffset));
	return true;
}

void FormattedTextLine::AppendCharacter(int32_t c)
{
	auto len = GetLength();
	auto absLen = GetAbsLength();
	m_unformattedLine.AppendCharacter(c);
	if(m_startAnchorPoint.IsValid()) // The line may not be initialized at this point yet
		ShiftAnchors(len, 0, 1, absLen);
	m_bDirty = true;
}

FormattedText &FormattedTextLine::GetTargetText() const { return m_text; }

TextLine &FormattedTextLine::Format()
{
	if(m_bDirty == false)
		return m_formattedLine;
	m_bDirty = false;
	m_formattedLine.Clear();
	m_unformattedCharIndexToFormatted.clear();
	m_formattedCharIndexToUnformatted.clear();
	auto len = m_unformattedLine.GetLength();
	m_formattedLine.Reserve(len);
	m_unformattedCharIndexToFormatted.resize(m_unformattedLine.GetAbsLength());
	m_formattedCharIndexToUnformatted.reserve(m_unformattedLine.GetAbsLength());
	auto lineStartOffset = GetStartOffset();
	auto lineView = Utf8StringView {m_unformattedLine.GetText()};

	auto curTagIdx = 0u;
	TextOffset offset = 0u;
	while(offset < len) {
		if(curTagIdx < m_tagComponents.size()) {
			auto &tagComponent = m_tagComponents.at(curTagIdx);
			auto startOffset = tagComponent->GetStartAnchorPoint()->GetTextCharOffset() - lineStartOffset;
			if(offset == startOffset) {
				auto formattedIdx = m_formattedLine.GetLength();
				if(tagComponent->IsClosingTag() && !tagComponent->IsEscape() && formattedIdx > 0)
					--formattedIdx;
				for(auto i = offset; i < std::min(offset + tagComponent->GetLength(), len); ++i)
					m_unformattedCharIndexToFormatted.at(i) = formattedIdx;
				offset += tagComponent->GetLength();
				++curTagIdx;
				continue;
			}
		}
		auto c = m_unformattedLine.At(offset);
		m_unformattedCharIndexToFormatted.at(offset) = m_formattedLine.GetLength();
		m_formattedCharIndexToUnformatted.push_back(offset);
		m_formattedLine.AppendCharacter(c);
		++offset;
	}
	for(auto i = offset; i < m_unformattedCharIndexToFormatted.size(); ++i)
		m_unformattedCharIndexToFormatted.at(i) = m_formattedLine.GetLength();
	return m_formattedLine;
}

CharOffset FormattedTextLine::GetFormattedCharOffset(CharOffset offset) const
{
	if(offset == m_unformattedCharIndexToFormatted.size())
		return m_formattedLine.GetLength(); // New-line or EOF
	if(offset > m_unformattedCharIndexToFormatted.size())
		return LAST_CHAR;
	return m_unformattedCharIndexToFormatted.at(offset);
}

CharOffset FormattedTextLine::GetUnformattedCharOffset(CharOffset offset) const
{
	if(offset == m_formattedCharIndexToUnformatted.size())
		return m_unformattedLine.GetLength(); // New-line or EOF
	if(offset > m_formattedCharIndexToUnformatted.size())
		return LAST_CHAR;
	return m_formattedCharIndexToUnformatted.at(offset);
}

pragma::util::TSharedHandle<AnchorPoint> FormattedTextLine::CreateAnchorPoint(CharOffset charOffset, bool allowOutOfBounds)
{
	if(allowOutOfBounds == false && charOffset > GetLength())
		return {};
	auto anchorPoint = AnchorPoint::Create(*this);
	anchorPoint->SetOffset(GetStartOffset() + charOffset);
	anchorPoint->SetParent(GetStartAnchorPoint());
	return anchorPoint;
}

pragma::util::TSharedHandle<TextTagComponent> FormattedTextLine::ParseTagComponent(CharOffset offset, const Utf8StringView &str)
{
	if(GetTargetText().AreEscapesEnabled() && str.length() >= 2 && str.at(0) == '{' && str.at(1) == '{') {
		auto startAnchor = CreateAnchorPoint(offset);
		auto endAnchor = CreateAnchorPoint(offset);
		return pragma::util::TSharedHandle<TextTagComponent> {new TextEscapeComponent {"escape", startAnchor, endAnchor}};
	}
	if(str.empty() || str.length() < (TextTag::TAG_PREFIX.length() + TextTag::TAG_POSTFIX.length()) || str.substr(0, TextTag::TAG_PREFIX.length()) != TextTag::TAG_PREFIX)
		return {};
	auto isClosingTag = false;
	enum class Stage : uint8_t { TagName = 0u, Label, Arguments };
	auto stage = Stage::TagName;
	std::string tagName {};
	std::string label {};
	std::vector<std::string> args {};
	auto startOffset = TextTag::TAG_PREFIX.length();
	auto curOffset = startOffset;
	auto bStringInQuotes = false;
	while(curOffset < str.length()) {
		auto token = str.at(curOffset);
		auto controlToken = token;
		if(bStringInQuotes && token != '\0' && token != '\"')
			controlToken = ' '; // Arbitrary token which must reach 'default' branch
		switch(controlToken) {
		case '\0':
			return {};
		case ':':
			stage = Stage::Arguments;
			break;
		case '#':
			if(stage == Stage::TagName)
				stage = Stage::Label;
			break;
		case ',':
			if(stage == Stage::Arguments) {
				if(args.empty())
					args.push_back(""); // First argument is empty
				args.push_back("");
			}
			break;
		case '/':
			if(curOffset == startOffset)
				isClosingTag = true;
			break;
		case '"':
			bStringInQuotes = !bStringInQuotes;
			break;
		default:
			{
				if(controlToken == TextTag::TAG_POSTFIX.front() && str.substr(curOffset, TextTag::TAG_POSTFIX.length()) == TextTag::TAG_POSTFIX) {
					auto endOffset = curOffset + TextTag::TAG_POSTFIX.length() - 1;
					auto startAnchor = CreateAnchorPoint(offset);
					auto endAnchor = CreateAnchorPoint(offset + endOffset);
					if(isClosingTag == false)
						return pragma::util::TSharedHandle<TextTagComponent> {new TextOpeningTagComponent {tagName, label, args, startAnchor, endAnchor}};
					else
						return pragma::util::TSharedHandle<TextTagComponent> {new TextTagComponent {tagName, startAnchor, endAnchor}};
				}
				switch(stage) {
				case Stage::TagName:
					tagName += token;
					break;
				case Stage::Label:
					label += token;
					break;
				default:
					if(args.empty())
						args.push_back("");
					args.back() += token;
					break;
				}
				break;
			}
		}
		++curOffset;
	}
	return {};
}

#ifdef ENABLE_FORMATTED_TEXT_UNIT_TESTS
bool FormattedTextLine::Validate(std::stringstream &msg) const { return m_unformattedLine.Validate(msg) && m_formattedLine.Validate(msg); }
#endif

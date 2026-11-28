// Ports of VSTGUI 4.3 (macOS) CParamDisplay, CTextLabel, CTextEdit, COptionMenu,
// CTextButton and CCheckBox drawing and mouse behaviour.
#include "vstgui_shim.h"

namespace
{
// ccontrol.h
constexpr int32_t kShadowTextStyle = 1 << 2;
constexpr int32_t kNoTextStyle = 1 << 11;
constexpr int32_t kNoDrawStyle = 1 << 12;
constexpr int32_t kNoFrameStyle = 1 << 14;
constexpr int32_t kRoundRectStyle = 1 << 15;

struct TextFont
{
	juce::Font font;
	double capHeight;

	TextFont(const char* family, float points)
		: font(juce::FontOptions(family, points, juce::Font::plain).withPointHeight(points))
	{
		juce::GlyphArrangement ga;
		ga.addLineOfText(font, "H", 0.0f, 0.0f);
		juce::Path p;
		ga.createPath(p);
		capHeight = p.getBounds().getHeight();
		if (capHeight <= 0.0)
			capHeight = points * 0.716;
	}
};

// kNormalFont and kSystemFont of VSTGUI 4.3 on macOS (cfont.cpp).
const TextFont& normalFont()
{
	static const TextFont f("Arial", 12.0f);
	return f;
}

const TextFont& systemFont()
{
	static const TextFont f("Lucida Grande", 12.0f);
	return f;
}

// CDrawContext::drawString (string, rect, align): the baseline sits half a cap
// height below the rect's vertical centre; x follows the alignment.
void drawStringInRect(juce::Graphics& g, const TextFont& tf, const juce::String& text,
					  juce::Rectangle<float> rect, CHoriTxtAlign align)
{
	if (text.isEmpty())
		return;
	const float baseline = std::round((float)(rect.getCentreY() + tf.capHeight / 2.0));
	float x = rect.getX();
	if (align != kLeftText)
	{
		const float w = juce::GlyphArrangement::getStringWidth(tf.font, text);
		x = align == kRightText ? rect.getRight() - w : rect.getX() + rect.getWidth() / 2.0f - w / 2.0f;
	}
	juce::GlyphArrangement ga;
	ga.addLineOfText(tf.font, text, x, baseline);
	ga.draw(g);
}

// VSTGUI strokes a rect inset by half the line width.
juce::Rectangle<float> frameRectOf(const juce::Rectangle<int>& r, CCoord lineWidth)
{
	return r.toFloat().reduced((float)(lineWidth / 2.0));
}

bool insideView(juce::Component& c, const juce::MouseEvent& e)
{
	const auto p = e.getEventRelativeTo(&c).position;
	return p.x >= 0 && p.y >= 0 && p.x <= (float)c.getWidth() && p.y <= (float)c.getHeight();
}
} // namespace

// ---------------------------------------------------------------------------
// CParamDisplay
// ---------------------------------------------------------------------------

CParamDisplay::CParamDisplay(const CRect& size, CBitmap* bg, const int32_t s) : CControl(size, nullptr, -1, bg), style(s) {}

void CParamDisplay::drawBack(juce::Graphics& g)
{
	if (pBackground)
	{
		pBackground->draw(g, getLocalBounds());
		return;
	}
	const bool strokePath = !(style & kNoFrameStyle);
	const auto bounds = getLocalBounds();
	if (style & kRoundRectStyle)
	{
		const auto r = frameRectOf(bounds, frameWidth);
		g.setColour(backColor.toJuce());
		g.fillRoundedRectangle(r, 6.0f);
		if (strokePath)
		{
			g.setColour(frameColor.toJuce());
			g.drawRoundedRectangle(r, 6.0f, (float)frameWidth);
		}
	}
	else
	{
		g.setColour(backColor.toJuce());
		g.fillRect(strokePath ? frameRectOf(bounds, frameWidth) : bounds.toFloat());
		if (strokePath)
		{
			g.setColour(frameColor.toJuce());
			g.drawRect(bounds, (int)frameWidth);
		}
	}
}

void CParamDisplay::drawPlatformText(juce::Graphics& g, const juce::String& t)
{
	if (style & kNoTextStyle)
		return;
	juce::Graphics::ScopedSaveState state(g);
	g.reduceClipRegion(getLocalBounds());
	const auto textRect = getLocalBounds().toFloat();
	if (style & kShadowTextStyle)
	{
		g.setColour(juce::Colour(255, 0, 0));
		drawStringInRect(g, normalFont(), t, textRect.translated(1.0f, 1.0f), horiTxtAlign);
	}
	g.setColour(fontColor.toJuce());
	drawStringInRect(g, normalFont(), t, textRect, horiTxtAlign);
}

void CParamDisplay::paint(juce::Graphics& g)
{
	if (style & kNoDrawStyle)
		return;
	drawBack(g);
	drawPlatformText(g, juce::String::formatted("%.2f", (double)value));
}

// ---------------------------------------------------------------------------
// CTextLabel
// ---------------------------------------------------------------------------

CTextLabel::CTextLabel(const CRect& size, UTF8StringPtr txt, CBitmap* bg, const int32_t s)
	: CParamDisplay(size, bg, s), text(juce::String::fromUTF8(txt ? txt : ""))
{
}

void CTextLabel::setText(UTF8StringPtr txt)
{
	const juce::String t = juce::String::fromUTF8(txt ? txt : "");
	if (txt && t == text)
		return;
	text = t;
	repaint();
}

void CTextLabel::paint(juce::Graphics& g)
{
	drawBack(g);
	drawPlatformText(g, text);
}

// ---------------------------------------------------------------------------
// CTextEdit
// ---------------------------------------------------------------------------

// VSTGUI's CFrame::onMouseDown drops the focus of a CTextEdit on any click that
// does not land on the native text field, which commits the edit.
struct CTextEdit::OutsideClickListener : public juce::MouseListener
{
	explicit OutsideClickListener(CTextEdit& o) : owner(o)
	{
		juce::Desktop::getInstance().addGlobalMouseListener(this);
	}
	~OutsideClickListener() override { juce::Desktop::getInstance().removeGlobalMouseListener(this); }

	void mouseDown(const juce::MouseEvent& e) override
	{
		auto* ed = owner.editor.get();
		if (ed == nullptr)
			return;
		if (e.eventComponent == ed || (e.eventComponent != nullptr && ed->isParentOf(e.eventComponent)))
			return;
		owner.looseFocus();
	}

	CTextEdit& owner;
};

CTextEdit::CTextEdit(const CRect& size, IControlListener* l, int32_t t, UTF8StringPtr txt, CBitmap* bg, const int32_t s)
	: CTextLabel(size, txt, bg, s)
{
	listener = l;
	tag = t;
}

CTextEdit::~CTextEdit()
{
	outsideClicks.reset();
}

void CTextEdit::setText(UTF8StringPtr txt)
{
	CTextLabel::setText(txt);
	if (editor)
		editor->setText(text, false);
}

void CTextEdit::paint(juce::Graphics& g)
{
	if (editor)
		drawBack(g);
	else
		CTextLabel::paint(g);
}

void CTextEdit::mouseDown(const juce::MouseEvent& e)
{
	if (e.mods.isLeftButtonDown() && !editor)
		startEditing();
}

void CTextEdit::resized()
{
	if (editor)
		editor->setBounds(getLocalBounds());
}

void CTextEdit::startEditing()
{
	editor = std::make_unique<juce::TextEditor>();
	auto& ed = *editor;
	ed.setMultiLine(false);
	ed.setReturnKeyStartsNewLine(false);
	ed.setScrollbarsShown(false);
	ed.setBorder(juce::BorderSize<int>(0));
	ed.setIndents(1, 0);
	ed.setFont(normalFont().font);
	ed.setJustification(horiTxtAlign == kLeftText ? juce::Justification::centredLeft
						: horiTxtAlign == kRightText ? juce::Justification::centredRight
													 : juce::Justification::centred);
	ed.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
	ed.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
	ed.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
	ed.setColour(juce::TextEditor::textColourId, fontColor.toJuce());
	ed.setColour(juce::CaretComponent::caretColourId, fontColor.toJuce());
	ed.setColour(juce::TextEditor::highlightColourId, fontColor.toJuce().withAlpha(0.35f));
	ed.setColour(juce::TextEditor::highlightedTextColourId, fontColor.toJuce());
	ed.setText(text, false);

	juce::Component::SafePointer<CTextEdit> self(this);
	ed.onReturnKey = [self] { if (self) self->endEditing(true); };
	ed.onEscapeKey = [self] { if (self) self->endEditing(false); };
	ed.onFocusLost = [self] { if (self) self->looseFocus(); };

	addAndMakeVisible(ed);
	ed.setBounds(getLocalBounds());
	outsideClicks = std::make_unique<OutsideClickListener>(*this);
	ed.grabKeyboardFocus();
	ed.selectAll();
	repaint();
}

// CTextEdit::updateText: the field's text replaces the label text and the
// listener is notified only when it differs.
void CTextEdit::endEditing(bool commitText)
{
	if (!editor)
		return;
	juce::Component::SafePointer<CTextEdit> self(this);
	std::unique_ptr<juce::TextEditor> ed = std::move(editor);
	outsideClicks.reset();
	const juce::String newText = ed->getText();
	ed->setVisible(false);
	removeChildComponent(ed.get());
	// The editor may be running one of its own callbacks, so destroy it later.
	auto keep = std::make_shared<std::unique_ptr<juce::TextEditor>>(std::move(ed));
	juce::MessageManager::callAsync([keep] { keep->reset(); });

	if (commitText && newText != text)
	{
		beginEdit();
		CTextLabel::setText(newText.toRawUTF8());
		valueChanged();
		endEdit();
	}
	if (self)
		self->repaint();
}

void CTextEdit::looseFocus()
{
	endEditing(true);
}

// ---------------------------------------------------------------------------
// COptionMenu
// ---------------------------------------------------------------------------

COptionMenu::COptionMenu(const CRect& size, IControlListener* l, int32_t t, CBitmap* bg, CBitmap*, const int32_t s)
	: CParamDisplay(size, bg, s)
{
	listener = l;
	tag = t;
}

void COptionMenu::addEntry(UTF8StringPtr title, int32_t index)
{
	const juce::String t = juce::String::fromUTF8(title ? title : "");
	if (index < 0 || index > (int32_t)entries.size())
		entries.push_back(t);
	else
		entries.insert(entries.begin() + index, t);
}

// currentIndex is deliberately kept, as in VSTGUI: after a rebuild the control
// shows whatever entry now sits at that index.
void COptionMenu::removeAllEntry()
{
	entries.clear();
	repaint();
}

// Out-of-range values (including -1) are ignored, as in COptionMenu::setValue.
void COptionMenu::setValue(float v)
{
	const int32_t i = (int32_t)v;
	if (i < 0 || i >= getNbEntries())
		return;
	currentIndex = i;
	CParamDisplay::setValue(v);
}

void COptionMenu::paint(juce::Graphics& g)
{
	drawBack(g);
	if (currentIndex >= 0 && currentIndex < getNbEntries())
		drawPlatformText(g, entries[(size_t)currentIndex]);
}

// Style 0 on macOS is a pull-down NSPopUpButtonCell: the list opens below the
// control and no entry is checked.
void COptionMenu::mouseDown(const juce::MouseEvent&)
{
	if (entries.empty())
		return;
	juce::PopupMenu menu;
	for (size_t i = 0; i < entries.size(); ++i)
		menu.addItem((int)i + 1, entries[i]);

	beginEdit();
	juce::Component::SafePointer<COptionMenu> self(this);
	menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()),
					   [self](int result)
					   {
						   if (!self)
							   return;
						   if (result > 0)
						   {
							   self->setValue((float)(result - 1));
							   self->valueChanged();
							   self->repaint();
						   }
						   self->endEdit();
					   });
}

// ---------------------------------------------------------------------------
// CTextButton
// ---------------------------------------------------------------------------

CTextButton::CTextButton(const CRect& size, IControlListener* l, int32_t t, UTF8StringPtr ti, Style s)
	: CControl(size, l, t), title(juce::String::fromUTF8(ti ? ti : "")), style(s)
{
	gradient = CGradient::create(0, 1, CColor(220, 220, 220, 255), CColor(180, 180, 180, 255));
	gradientHighlighted = CGradient::create(0, 1, CColor(180, 180, 180, 255), CColor(100, 100, 100, 255));
}

CTextButton::~CTextButton()
{
	if (gradient)
		gradient->forget();
	if (gradientHighlighted)
		gradientHighlighted->forget();
}

void CTextButton::setGradient(CGradient* gr)
{
	if (gradient)
		gradient->forget();
	gradient = gr;
	repaint();
}

void CTextButton::setGradientHighlighted(CGradient* gr)
{
	if (gradientHighlighted)
		gradientHighlighted->forget();
	gradientHighlighted = gr;
	repaint();
}

void CTextButton::paint(juce::Graphics& g)
{
	const bool highlight = value > 0.5f;
	const auto r = frameRectOf(getLocalBounds(), frameWidth);
	if (gradient && gradientHighlighted)
	{
		const CGradient* gr = highlight ? gradientHighlighted : gradient;
		g.setGradientFill(juce::ColourGradient(gr->color1.toJuce(), r.getX(), r.getY(),
											   gr->color2.toJuce(), r.getX(), r.getBottom(), false));
		g.fillRoundedRectangle(r, (float)roundRadius);
		g.setColour((highlight ? frameColorHighlighted : frameColor).toJuce());
		g.drawRoundedRectangle(r, (float)roundRadius, (float)frameWidth);
	}
	g.setColour((highlight ? textColorHighlighted : textColor).toJuce());
	drawStringInRect(g, systemFont(), title, r, kCenterText);
}

void CTextButton::updatePressed(const juce::MouseEvent& e)
{
	if (insideView(*this, e))
		value = fEntryState == vmin ? vmax : vmin;
	else
		value = fEntryState == vmin ? vmin : vmax;
	repaint();
}

void CTextButton::mouseDown(const juce::MouseEvent& e)
{
	if (!e.mods.isLeftButtonDown())
		return;
	fEntryState = value;
	editing = true;
	beginEdit();
	updatePressed(e);
}

void CTextButton::mouseDrag(const juce::MouseEvent& e)
{
	if (editing)
		updatePressed(e);
}

void CTextButton::mouseUp(const juce::MouseEvent&)
{
	if (!editing)
		return;
	editing = false;
	if (value != fEntryState)
	{
		valueChanged();
		if (style == kKickStyle)
		{
			value = vmin;
			valueChanged();
		}
		repaint();
	}
	endEdit();
}

// ---------------------------------------------------------------------------
// CCheckBox
// ---------------------------------------------------------------------------

CCheckBox::CCheckBox(const CRect& size, IControlListener* l, int32_t t, UTF8StringPtr ti, CBitmap* bmp, int32_t s)
	: CControl(size, l, t, bmp), title(juce::String::fromUTF8(ti ? ti : "")), style(s)
{
}

void CCheckBox::paint(juce::Graphics& g)
{
	const float norm = (vmax > vmin) ? (value - vmin) / (vmax - vmin) : 0.0f;
	const auto& tf = systemFont();
	juce::Rectangle<float> box;

	if (pBackground)
	{
		const int w = juce::roundToInt(pBackground->getWidth());
		const int h = juce::roundToInt(pBackground->getHeight() / 6);
		box = juce::Rectangle<float>(0.0f, 0.0f, (float)w, (float)h);
		CPoint off;
		if (norm == 0.5f)
			off.y = h;
		else if (norm > 0.5f)
			off.y = h * 2;
		if (hilight)
			off.y += pBackground->getHeight() / 2.0;
		pBackground->draw(g, juce::Rectangle<int>(0, 0, w, h), off);
	}
	else
	{
		const float size = std::floor((float)tf.capHeight + 2.5f);
		box = juce::Rectangle<float>(1.0f, std::ceil(((float)getHeight() - size) / 2.0f), size, size);
		g.setColour(boxFillColor.toJuce());
		g.fillRect(box);
		g.setColour(boxFrameColor.toJuce());
		g.drawRect(box, 1.0f);

		if (hilight)
		{
			g.setColour(boxFrameColor.toJuce().withMultipliedAlpha(0.5f));
			g.drawRect(box.reduced(1.0f), 1.0f);
		}

		g.setColour(checkMarkColor.toJuce());
		const float inset = 2.0f;
		if (norm == 0.5f)
			g.drawLine(box.getX() + inset, box.getCentreY(), box.getRight() - inset, box.getCentreY(), 2.0f);
		else if (norm > 0.5f)
		{
			juce::Path p;
			p.startNewSubPath(box.getX() + inset, box.getCentreY());
			p.lineTo(box.getCentreX(), box.getBottom() - inset);
			p.lineTo(box.getRight() + 1.0f, box.getY() - 1.0f);
			g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
		}
	}

	if (title.isNotEmpty())
	{
		// CDrawContext::drawString (string, point): the point is the baseline origin.
		g.setColour(fontColor.toJuce());
		juce::GlyphArrangement ga;
		ga.addLineOfText(tf.font, title, box.getRight() + 5.0f, std::round(box.getBottom() - 1.0f));
		ga.draw(g);
	}
}

void CCheckBox::updateHilight(const juce::MouseEvent& e)
{
	const bool inside = insideView(*this, e);
	if (inside != hilight)
	{
		hilight = inside;
		repaint();
	}
}

void CCheckBox::mouseDown(const juce::MouseEvent& e)
{
	if (!e.mods.isLeftButtonDown())
		return;
	editing = true;
	beginEdit();
	previousValue = value;
	updateHilight(e);
}

void CCheckBox::mouseDrag(const juce::MouseEvent& e)
{
	if (editing)
		updateHilight(e);
}

void CCheckBox::mouseUp(const juce::MouseEvent& e)
{
	if (!editing)
		return;
	editing = false;
	hilight = false;
	value = insideView(*this, e) ? ((previousValue < vmax) ? vmax : vmin) : previousValue;
	if (value != previousValue)
		valueChanged();
	repaint();
	endEdit();
}

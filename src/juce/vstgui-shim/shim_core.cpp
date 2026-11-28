#include "vstgui_shim.h"
#include "BinaryData.h"

juce::Rectangle<int> CRect::toJuce() const
{
	const int l = juce::roundToInt(left);
	const int t = juce::roundToInt(top);
	return { l, t, juce::roundToInt(right) - l, juce::roundToInt(bottom) - t };
}

juce::Font shimNormalFont()
{
	return juce::Font(juce::FontOptions("Arial", 12.0f, juce::Font::plain).withPointHeight(12.0f));
}

CBitmap::CBitmap(const char* resourceName)
{
	for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
	{
		if (juce::String(BinaryData::originalFilenames[i]) == resourceName)
		{
			int size = 0;
			if (const char* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size))
				image = juce::ImageCache::getFromMemory(data, size);
			break;
		}
	}
	jassert(image.isValid());
}

void CBitmap::draw(juce::Graphics& g, const juce::Rectangle<int>& dest, CPoint srcOffset) const
{
	if (!image.isValid())
		return;

	juce::Graphics::ScopedSaveState state(g);
	g.reduceClipRegion(dest);
	g.drawImageAt(image, dest.getX() - juce::roundToInt(srcOffset.x), dest.getY() - juce::roundToInt(srcOffset.y));
}

CView::CView(const CRect& size) : viewSize(size)
{
	// VSTGUI views start visible; addView() must not override a later setVisible(false).
	juce::Component::setVisible(true);
	setBounds(size.toJuce());
}

void CView::setViewSize(const CRect& size)
{
	viewSize = size;
	setBounds(size.toJuce());
}

CFrame* CView::getFrame() const
{
	if (auto* self = dynamic_cast<const CFrame*>(this))
		return const_cast<CFrame*>(self);
	return findParentComponentOfClass<CFrame>();
}

VSTGUIEditorInterface* CView::getEditor() const
{
	CFrame* f = getFrame();
	return f ? f->getEditor() : nullptr;
}

CViewContainer::CViewContainer(const CRect& size) : CView(size)
{
}

CViewContainer::~CViewContainer()
{
	for (auto* child : children)
	{
		removeChildComponent(child);
		child->forget();
	}
	if (background)
		background->forget();
}

bool CViewContainer::addView(CView* view)
{
	if (!view)
		return false;
	children.push_back(view);
	addChildComponent(view);
	return true;
}

void CViewContainer::setBackground(CBitmap* bitmap)
{
	if (bitmap)
		bitmap->remember();
	if (background)
		background->forget();
	background = bitmap;
	repaint();
}

void CViewContainer::paint(juce::Graphics& g)
{
	if (background)
		background->draw(g, getLocalBounds());
	else if (backgroundColor.alpha != 0)
	{
		g.setColour(backgroundColor.toJuce());
		g.fillRect(getLocalBounds());
	}
}

CFrame::CFrame(const CRect& size, VSTGUIEditorInterface* ed) : CViewContainer(size), editor(ed)
{
}

bool CFrame::open(void* ptr)
{
	if (auto* parent = static_cast<juce::Component*>(ptr))
	{
		parent->addAndMakeVisible(this);
		return true;
	}
	return false;
}

CControl::CControl(const CRect& size, IControlListener* l, int32_t t, CBitmap* background)
	: CView(size), listener(l), tag(t), pBackground(background)
{
	if (pBackground)
		pBackground->remember();
}

CControl::~CControl()
{
	if (pBackground)
		pBackground->forget();
}

void CControl::beginEdit()
{
	if (auto* ed = getEditor())
		ed->beginEdit(tag);
}

void CControl::endEdit()
{
	if (auto* ed = getEditor())
		ed->endEdit(tag);
}

void CControl::valueChanged()
{
	if (!listener)
		return;
	auto call = [this] { listener->valueChanged(this); };
	auto* ed = getEditor();
	if (ed && ed->dispatch)
		ed->dispatch(call);
	else
		call();
}

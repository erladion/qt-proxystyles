#include "LumenStyle.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
#include <QHeaderView>
#include <QIconEngine>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QSlider>
#include <QSplitterHandle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>
#include <QTabBar>
#include <QTableView>
#include <QTextEdit>
#include <QTimer>
#include <QTreeView>
#include <QtMath>

namespace {

constexpr qreal RADIUS = 6.0;
constexpr qreal SMALL_RADIUS = 4.0;
// Small enough that a square viewport inside a 2px frame clears the rounded border
constexpr qreal VIEW_RADIUS = 4.0;
constexpr int FRAME_WIDTH = 2;
constexpr int CONTROL_HEIGHT = 32;
constexpr int BUTTON_PADDING = 14;
constexpr int BUTTON_MIN_WIDTH = 80;
constexpr int FIELD_PADDING = 8;
constexpr int ARROW_AREA = 28;
constexpr int SPIN_AREA = 22;
constexpr int INDICATOR_SIZE = 18;
constexpr int SCROLLBAR_EXTENT = 12;
constexpr int SCROLLBAR_MIN_SLIDER = 32;
constexpr int SLIDER_LENGTH = 18;
constexpr int SLIDER_TICK_SHIFT = 3;
constexpr int GROOVE_THICKNESS = 4;
constexpr qreal PROGRESS_THICKNESS = 6.0;
constexpr qreal TAB_BAR_THICKNESS = 3.0;
constexpr int TAB_MIN_EXTENT = 36;
constexpr int MENU_ITEM_HEIGHT = 28;
constexpr int MENU_ITEM_PADDING = 8;
constexpr int MENU_POPUP_INSET = 4;
constexpr int MENU_ARROW_COLUMN = 16;
constexpr int MENU_SHORTCUT_GAP = 28;
constexpr int BUSY_INTERVAL_MS = 16;
constexpr int BUSY_CYCLE_MS = 1500;
const char* const HOVER_PROPERTY = "_lumen_hover";

// ---------------------------------------------------------------------------
// Colors
// ---------------------------------------------------------------------------

QColor defaultAccent() {
  return QColor(0x2F, 0x6F, 0xEB);
}

QColor mix(const QColor& from, const QColor& to, qreal amount) {
  const qreal keep = 1.0 - amount;
  return QColor::fromRgbF(from.redF() * keep + to.redF() * amount, from.greenF() * keep + to.greenF() * amount,
                          from.blueF() * keep + to.blueF() * amount, from.alphaF() * keep + to.alphaF() * amount);
}

QColor withAlpha(QColor color, qreal alpha) {
  color.setAlphaF(qBound<qreal>(0.0, alpha, 1.0));
  return color;
}

bool isDarkColor(const QColor& color) {
  return qGray(color.rgb()) < 128;
}

QPalette::ColorGroup groupOf(const QStyleOption* option) {
  if (!(option->state & QStyle::State_Enabled)) {
    return QPalette::Disabled;
  }
  return (option->state & QStyle::State_Active) ? QPalette::Active : QPalette::Inactive;
}

QColor roleColor(const QStyleOption* option, QPalette::ColorRole role) {
  return option->palette.color(groupOf(option), role);
}

bool isDarkOption(const QStyleOption* option) {
  return isDarkColor(option->palette.color(QPalette::Active, QPalette::Window));
}

// A grey between Window and WindowText, so it follows any palette
QColor neutral(const QStyleOption* option, qreal lightAmount, qreal darkAmount) {
  const QColor window = option->palette.color(QPalette::Active, QPalette::Window);
  const QColor text = option->palette.color(QPalette::Active, QPalette::WindowText);
  return mix(window, text, isDarkColor(window) ? darkAmount : lightAmount);
}

QColor borderColor(const QStyleOption* option) {
  return neutral(option, 0.16, 0.20);
}

QColor strongBorderColor(const QStyleOption* option) {
  return neutral(option, 0.34, 0.38);
}

QColor trackColor(const QStyleOption* option) {
  return neutral(option, 0.14, 0.22);
}

QColor overlay(const QStyleOption* option, QPalette::ColorRole role, qreal strength = 1.0) {
  const qreal alpha = (isDarkOption(option) ? 0.08 : 0.05) * strength;
  return withAlpha(option->palette.color(QPalette::Active, role), alpha);
}

QColor accentHover(const QColor& accent, bool dark) {
  return dark ? accent.lighter(112) : accent.darker(108);
}

QColor accentPressed(const QColor& accent, bool dark) {
  return dark ? accent.darker(112) : accent.darker(120);
}

// Selected items: a Highlight tint over Base that keeps Text readable
QColor selectionColor(const QStyleOption* option) {
  const QColor base = option->palette.color(QPalette::Active, QPalette::Base);
  const QColor accent = option->palette.color(QPalette::Active, QPalette::Highlight);
  qreal amount = isDarkColor(base) ? 0.38 : 0.2;
  if (!(option->state & QStyle::State_Active)) {
    amount *= 0.6;
  }
  return mix(base, accent, amount);
}

// Opaque, so overlapping row and cell fills don't stack up
QColor rowHoverColor(const QStyleOption* option) {
  const QColor base = option->palette.color(QPalette::Active, QPalette::Base);
  return mix(base, option->palette.color(QPalette::Active, QPalette::Text), isDarkColor(base) ? 0.07 : 0.04);
}

QColor dimmed(const QStyleOption* option, QPalette::ColorRole role, QPalette::ColorRole background) {
  return mix(roleColor(option, role), roleColor(option, background), 0.4);
}

bool hasKeyboardFocus(const QStyleOption* option) {
  return (option->state & QStyle::State_HasFocus) && (option->state & QStyle::State_KeyboardFocusChange);
}

// ---------------------------------------------------------------------------
// Shapes and glyphs
// ---------------------------------------------------------------------------

void fillRounded(QPainter* painter, const QRectF& rect, qreal radius, const QBrush& fill,
                 const QColor& border = QColor(), qreal borderWidth = 1.0) {
  const bool hasBorder = border.isValid() && border.alpha() > 0;
  if (fill.style() == Qt::NoBrush && !hasBorder) {
    return;
  }
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  QRectF shape = rect;
  qreal shapeRadius = radius;
  if (hasBorder) {
    // Inset by half the pen so the stroke stays crisp and inside rect
    const qreal inset = borderWidth / 2.0;
    shape.adjust(inset, inset, -inset, -inset);
    shapeRadius = qMax<qreal>(0.0, radius - inset);
    painter->setPen(QPen(border, borderWidth));
  } else {
    painter->setPen(Qt::NoPen);
  }
  painter->setBrush(fill);
  painter->drawRoundedRect(shape, shapeRadius, shapeRadius);
  painter->restore();
}

void fillEllipse(QPainter* painter, const QRectF& rect, const QBrush& fill, const QColor& border = QColor(),
                 qreal borderWidth = 1.0) {
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  QRectF shape = rect;
  if (border.isValid() && border.alpha() > 0) {
    const qreal inset = borderWidth / 2.0;
    shape.adjust(inset, inset, -inset, -inset);
    painter->setPen(QPen(border, borderWidth));
  } else {
    painter->setPen(Qt::NoPen);
  }
  painter->setBrush(fill);
  painter->drawEllipse(shape);
  painter->restore();
}

void drawChevron(QPainter* painter, const QRectF& rect, Qt::ArrowType direction, const QColor& color, qreal size,
                 qreal penWidth = 1.5) {
  const QPointF center = rect.center();
  const qreal half = size / 2.0;
  const qreal depth = size / 4.0;
  QPointF points[3];
  switch (direction) {
    case Qt::UpArrow:
      points[0] = center + QPointF(-half, depth);
      points[1] = center + QPointF(0, -depth);
      points[2] = center + QPointF(half, depth);
      break;
    case Qt::DownArrow:
      points[0] = center + QPointF(-half, -depth);
      points[1] = center + QPointF(0, depth);
      points[2] = center + QPointF(half, -depth);
      break;
    case Qt::LeftArrow:
      points[0] = center + QPointF(depth, -half);
      points[1] = center + QPointF(-depth, 0);
      points[2] = center + QPointF(depth, half);
      break;
    case Qt::RightArrow:
      points[0] = center + QPointF(-depth, -half);
      points[1] = center + QPointF(depth, 0);
      points[2] = center + QPointF(-depth, half);
      break;
    default:
      return;
  }
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  QPen pen(color, penWidth);
  pen.setCapStyle(Qt::RoundCap);
  pen.setJoinStyle(Qt::RoundJoin);
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);
  painter->drawPolyline(points, 3);
  painter->restore();
}

void drawCheckMark(QPainter* painter, const QRectF& box, const QColor& color, qreal penWidth) {
  const qreal s = box.width();
  const QPointF points[3] = {box.topLeft() + QPointF(s * 0.25, s * 0.52), box.topLeft() + QPointF(s * 0.43, s * 0.7),
                             box.topLeft() + QPointF(s * 0.76, s * 0.33)};
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  QPen pen(color, penWidth);
  pen.setCapStyle(Qt::RoundCap);
  pen.setJoinStyle(Qt::RoundJoin);
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);
  painter->drawPolyline(points, 3);
  painter->restore();
}

enum class Glyph {
  Close,
  Clear,
  Maximize,
  Minimize,
  Restore,
  Help,
  ChevronLeft,
  ChevronRight,
  ChevronUp,
  ChevronDown,
  DoubleLeft,
  DoubleRight,
  DoubleDown
};

void drawGlyph(QPainter* painter, const QRectF& rect, Glyph glyph, const QColor& color, qreal penWidth) {
  const qreal s = qMin(rect.width(), rect.height());
  QRectF box(0, 0, s, s);
  box.moveCenter(rect.center());

  switch (glyph) {
    case Glyph::ChevronLeft:
      drawChevron(painter, box, Qt::LeftArrow, color, s * 0.5, penWidth);
      return;
    case Glyph::ChevronRight:
      drawChevron(painter, box, Qt::RightArrow, color, s * 0.5, penWidth);
      return;
    case Glyph::ChevronUp:
      drawChevron(painter, box, Qt::UpArrow, color, s * 0.5, penWidth);
      return;
    case Glyph::ChevronDown:
      drawChevron(painter, box, Qt::DownArrow, color, s * 0.5, penWidth);
      return;
    case Glyph::DoubleLeft:
    case Glyph::DoubleRight: {
      const Qt::ArrowType direction = glyph == Glyph::DoubleLeft ? Qt::LeftArrow : Qt::RightArrow;
      const qreal offset = s * 0.12;
      drawChevron(painter, box.translated(-offset, 0), direction, color, s * 0.42, penWidth);
      drawChevron(painter, box.translated(offset, 0), direction, color, s * 0.42, penWidth);
      return;
    }
    case Glyph::DoubleDown: {
      const qreal offset = s * 0.12;
      drawChevron(painter, box.translated(0, -offset), Qt::DownArrow, color, s * 0.42, penWidth);
      drawChevron(painter, box.translated(0, offset), Qt::DownArrow, color, s * 0.42, penWidth);
      return;
    }
    default:
      break;
  }

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  QPen pen(color, penWidth);
  pen.setCapStyle(Qt::RoundCap);
  pen.setJoinStyle(Qt::RoundJoin);
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);
  switch (glyph) {
    case Glyph::Close:
    case Glyph::Clear: {
      const qreal inset = s * (glyph == Glyph::Clear ? 0.34 : 0.3);
      const QRectF cross = box.adjusted(inset, inset, -inset, -inset);
      painter->drawLine(cross.topLeft(), cross.bottomRight());
      painter->drawLine(cross.topRight(), cross.bottomLeft());
      break;
    }
    case Glyph::Maximize: {
      const qreal inset = s * 0.28;
      painter->drawRoundedRect(box.adjusted(inset, inset, -inset, -inset), 1.0, 1.0);
      break;
    }
    case Glyph::Minimize: {
      const qreal y = box.center().y() + s * 0.1;
      painter->drawLine(QPointF(box.left() + s * 0.28, y), QPointF(box.right() - s * 0.28, y));
      break;
    }
    case Glyph::Restore: {
      const qreal inset = s * 0.28;
      const qreal shift = s * 0.1;
      const QRectF front(box.left() + inset, box.top() + inset + shift, box.width() - 2 * inset - shift,
                         box.height() - 2 * inset - shift);
      painter->drawRoundedRect(front, 1.0, 1.0);
      const QPointF back[3] = {QPointF(front.left() + shift, front.top() - shift),
                               QPointF(front.right() + shift, front.top() - shift),
                               QPointF(front.right() + shift, front.bottom() - shift)};
      painter->drawPolyline(back, 3);
      break;
    }
    case Glyph::Help: {
      QFont font = painter->font();
      font.setPixelSize(qMax(6, qRound(s * 0.7)));
      font.setBold(true);
      painter->setFont(font);
      painter->drawText(box, Qt::AlignCenter, QStringLiteral("?"));
      break;
    }
    default:
      break;
  }
  painter->restore();
}

// Paints glyph icons on demand in the current application palette, so they follow theme changes
class GlyphIconEngine : public QIconEngine {
public:
  explicit GlyphIconEngine(Glyph glyph) : m_glyph(glyph) {}

  void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override {
    Q_UNUSED(state);
    const QPalette palette = QApplication::palette();
    const QPalette::ColorGroup group = mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active;
    QColor color = palette.color(group, QPalette::WindowText);
    if (m_glyph == Glyph::Clear) {
      color = mix(color, palette.color(group, QPalette::Base), 0.35);
    }
    drawGlyph(painter, QRectF(rect), m_glyph, color, qMax<qreal>(1.0, rect.width() / 12.0));
  }

  QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    paint(&painter, QRect(QPoint(0, 0), size), mode, state);
    return pixmap;
  }

  QIconEngine* clone() const override {
    return new GlyphIconEngine(m_glyph);
  }

private:
  Glyph m_glyph;
};

// ---------------------------------------------------------------------------
// Misc
// ---------------------------------------------------------------------------

bool isVerticalTab(QTabBar::Shape shape) {
  return shape == QTabBar::RoundedWest || shape == QTabBar::RoundedEast || shape == QTabBar::TriangularWest ||
         shape == QTabBar::TriangularEast;
}

// Maps a tab drawn as if on a north tab bar (page below) onto its real shape
QTransform tabTransform(const QStyleOptionTab* tab, QSizeF* localSize) {
  const QRect r = tab->rect;
  switch (tab->shape) {
    case QTabBar::RoundedSouth:
    case QTabBar::TriangularSouth:
      *localSize = QSizeF(r.width(), r.height());
      return QTransform(1, 0, 0, -1, r.left(), r.top() + r.height());
    case QTabBar::RoundedWest:
    case QTabBar::TriangularWest:
      *localSize = QSizeF(r.height(), r.width());
      return QTransform(0, 1, 1, 0, r.left(), r.top());
    case QTabBar::RoundedEast:
    case QTabBar::TriangularEast:
      *localSize = QSizeF(r.height(), r.width());
      return QTransform(0, 1, -1, 0, r.left() + r.width(), r.top());
    default:
      *localSize = QSizeF(r.width(), r.height());
      return QTransform::fromTranslate(r.left(), r.top());
  }
}

bool isHorizontal(const QStyleOptionProgressBar* bar) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
  return bar->orientation == Qt::Horizontal;
#else
  return bar->state & QStyle::State_Horizontal;
#endif
}

bool hasProgressLabel(const QStyleOptionProgressBar* bar) {
  return bar->textVisible && bar->minimum != bar->maximum && isHorizontal(bar);
}

QRectF progressTrack(const QRect& rect, bool horizontal) {
  const QRectF bounds(rect);
  if (horizontal) {
    return QRectF(bounds.left(), bounds.center().y() - PROGRESS_THICKNESS / 2.0, bounds.width(), PROGRESS_THICKNESS);
  }
  return QRectF(bounds.center().x() - PROGRESS_THICKNESS / 2.0, bounds.top(), PROGRESS_THICKNESS, bounds.height());
}

// Background of the viewport inside a scroll area, so the frame around it can match
QColor viewportColor(const QWidget* widget) {
  const QAbstractScrollArea* area = qobject_cast<const QAbstractScrollArea*>(widget);
  if (!area || !area->viewport()) {
    return QColor();
  }
  const QWidget* viewport = area->viewport();
  if (!viewport->autoFillBackground() || viewport->backgroundRole() == QPalette::NoRole) {
    return QColor();
  }
  return viewport->palette().color(viewport->backgroundRole());
}

bool isEditableText(const QWidget* widget) {
  if (const QTextEdit* edit = qobject_cast<const QTextEdit*>(widget)) {
    return !edit->isReadOnly();
  }
  if (const QPlainTextEdit* edit = qobject_cast<const QPlainTextEdit*>(widget)) {
    return !edit->isReadOnly();
  }
  return false;
}

bool wantsHover(const QWidget* widget) {
  return qobject_cast<const QAbstractButton*>(widget) || qobject_cast<const QComboBox*>(widget) ||
         qobject_cast<const QAbstractSpinBox*>(widget) || qobject_cast<const QAbstractSlider*>(widget) ||
         qobject_cast<const QTabBar*>(widget) || qobject_cast<const QLineEdit*>(widget) ||
         qobject_cast<const QSplitterHandle*>(widget) || qobject_cast<const QGroupBox*>(widget) ||
         qobject_cast<const QHeaderView*>(widget);
}

void enableHover(QWidget* widget) {
  if (widget && !widget->testAttribute(Qt::WA_Hover)) {
    widget->setAttribute(Qt::WA_Hover, true);
    widget->setProperty(HOVER_PROPERTY, true);
  }
}

void restoreHover(QWidget* widget) {
  if (widget && widget->property(HOVER_PROPERTY).toBool()) {
    widget->setAttribute(Qt::WA_Hover, false);
    widget->setProperty(HOVER_PROPERTY, QVariant());
  }
}

QFont groupTitleFont(const QWidget* widget) {
  QFont font = widget ? widget->font() : QApplication::font();
  font.setWeight(QFont::DemiBold);
  return font;
}

bool isAccentRole(QPalette::ColorRole role) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
  if (role == QPalette::Accent) {
    return true;
  }
#endif
  return role == QPalette::Highlight || role == QPalette::Link || role == QPalette::LinkVisited;
}

struct Scheme {
  QColor window;
  QColor text;
  QColor base;
  QColor alternateBase;
  QColor button;
  QColor toolTipBase;
  QColor toolTipText;
  QColor placeholder;
  QColor light;
  QColor midlight;
  QColor mid;
  QColor dark;
  QColor shadow;
  QColor linkVisited;
};

QPalette buildPalette(const Scheme& scheme, const QColor& accentColor) {
  const QColor accent = accentColor.isValid() ? accentColor : defaultAccent();
  const QColor onAccent = qGray(accent.rgb()) > 170 ? QColor(0x1D, 0x20, 0x26) : QColor(Qt::white);

  QPalette palette;
  const auto setAll = [&palette](QPalette::ColorRole role, const QColor& color) {
    palette.setColor(QPalette::Active, role, color);
    palette.setColor(QPalette::Inactive, role, color);
    palette.setColor(QPalette::Disabled, role, color);
  };
  setAll(QPalette::Window, scheme.window);
  setAll(QPalette::WindowText, scheme.text);
  setAll(QPalette::Base, scheme.base);
  setAll(QPalette::AlternateBase, scheme.alternateBase);
  setAll(QPalette::Button, scheme.button);
  setAll(QPalette::ButtonText, scheme.text);
  setAll(QPalette::Text, scheme.text);
  setAll(QPalette::BrightText, Qt::white);
  setAll(QPalette::Highlight, accent);
  setAll(QPalette::HighlightedText, onAccent);
  setAll(QPalette::ToolTipBase, scheme.toolTipBase);
  setAll(QPalette::ToolTipText, scheme.toolTipText);
  setAll(QPalette::PlaceholderText, scheme.placeholder);
  setAll(QPalette::Light, scheme.light);
  setAll(QPalette::Midlight, scheme.midlight);
  setAll(QPalette::Mid, scheme.mid);
  setAll(QPalette::Dark, scheme.dark);
  setAll(QPalette::Shadow, scheme.shadow);
  setAll(QPalette::Link, accent);
  setAll(QPalette::LinkVisited, scheme.linkVisited);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
  setAll(QPalette::Accent, accent);
#endif

  const QColor disabledText = mix(scheme.window, scheme.text, 0.4);
  palette.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
  palette.setColor(QPalette::Disabled, QPalette::Text, disabledText);
  palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
  palette.setColor(QPalette::Disabled, QPalette::PlaceholderText, mix(scheme.window, scheme.text, 0.28));
  palette.setColor(QPalette::Disabled, QPalette::Button, mix(scheme.button, scheme.window, 0.5));
  palette.setColor(QPalette::Disabled, QPalette::Base, mix(scheme.base, scheme.window, 0.4));
  palette.setColor(QPalette::Disabled, QPalette::Highlight, mix(scheme.window, scheme.text, 0.25));
  palette.setColor(QPalette::Disabled, QPalette::HighlightedText, scheme.window);
  return palette;
}

} // namespace

// ---------------------------------------------------------------------------
// Theme and palette
// ---------------------------------------------------------------------------

LumenStyle::LumenStyle(Theme theme, const QColor& accentColor)
    : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))),
      m_theme(theme),
      m_accentColor(accentColor.isValid() ? accentColor : defaultAccent()),
      m_paletteInstalled(false),
      m_systemIsDark(false),
      m_pBusyTimer(new QTimer(this)) {
  setObjectName(QStringLiteral("Lumen"));

  // Fallback for Qt versions without QStyleHints::colorScheme()
  if (qGuiApp) {
    m_systemIsDark = isDarkColor(QGuiApplication::palette().color(QPalette::Window));
  }

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  if (qGuiApp) {
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this]() {
      if (m_theme == Theme::System) {
        installPalette(false);
      }
    });
  }
#endif

  m_pBusyTimer->setInterval(BUSY_INTERVAL_MS);
  connect(m_pBusyTimer, &QTimer::timeout, this, [this]() {
    for (int i = m_busyWidgets.size() - 1; i >= 0; i--) {
      QWidget* widget = m_busyWidgets.at(i);
      const QProgressBar* bar = qobject_cast<const QProgressBar*>(widget);
      if (!widget || !widget->isVisible() || (bar && bar->minimum() != bar->maximum())) {
        m_busyWidgets.removeAt(i);
        continue;
      }
      widget->update();
    }
    if (m_busyWidgets.isEmpty()) {
      m_pBusyTimer->stop();
    }
  });
  m_clock.start();
}

LumenStyle::Theme LumenStyle::theme() const {
  return m_theme;
}

void LumenStyle::setTheme(Theme theme) {
  if (theme == m_theme) {
    return;
  }
  m_theme = theme;
  installPalette(false);
}

QColor LumenStyle::accentColor() const {
  return m_accentColor;
}

void LumenStyle::setAccentColor(const QColor& color) {
  if (!color.isValid() || color == m_accentColor) {
    return;
  }
  m_accentColor = color;
  installPalette(true);
}

bool LumenStyle::isDark() const {
  switch (m_theme) {
    case Theme::Light:
      return false;
    case Theme::Dark:
      return true;
    case Theme::System:
      break;
  }
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  if (qGuiApp) {
    const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme != Qt::ColorScheme::Unknown) {
      return scheme == Qt::ColorScheme::Dark;
    }
  }
#endif
  return m_systemIsDark;
}

QPalette LumenStyle::lightPalette(const QColor& accentColor) {
  Scheme scheme;
  scheme.window = QColor(0xF4, 0xF5, 0xF7);
  scheme.text = QColor(0x1D, 0x20, 0x26);
  scheme.base = QColor(0xFF, 0xFF, 0xFF);
  scheme.alternateBase = QColor(0xF7, 0xF8, 0xFA);
  scheme.button = QColor(0xFF, 0xFF, 0xFF);
  scheme.toolTipBase = QColor(0x2B, 0x2F, 0x36);
  scheme.toolTipText = QColor(0xF4, 0xF5, 0xF7);
  scheme.placeholder = QColor(0x8B, 0x91, 0x9B);
  scheme.light = QColor(0xFF, 0xFF, 0xFF);
  scheme.midlight = QColor(0xEC, 0xEE, 0xF1);
  scheme.mid = QColor(0xCD, 0xD1, 0xD7);
  scheme.dark = QColor(0x9D, 0xA3, 0xAC);
  scheme.shadow = QColor(0x5F, 0x66, 0x70);
  scheme.linkVisited = QColor(0x7C, 0x4D, 0xDB);
  return buildPalette(scheme, accentColor);
}

QPalette LumenStyle::darkPalette(const QColor& accentColor) {
  Scheme scheme;
  scheme.window = QColor(0x1C, 0x1E, 0x22);
  scheme.text = QColor(0xE7, 0xE9, 0xEC);
  scheme.base = QColor(0x24, 0x27, 0x2C);
  scheme.alternateBase = QColor(0x29, 0x2C, 0x32);
  scheme.button = QColor(0x2C, 0x30, 0x36);
  scheme.toolTipBase = QColor(0x33, 0x37, 0x3E);
  scheme.toolTipText = QColor(0xE7, 0xE9, 0xEC);
  scheme.placeholder = QColor(0x7E, 0x84, 0x8D);
  scheme.light = QColor(0x3A, 0x3E, 0x45);
  scheme.midlight = QColor(0x30, 0x34, 0x3A);
  scheme.mid = QColor(0x46, 0x4B, 0x53);
  scheme.dark = QColor(0x15, 0x17, 0x1A);
  scheme.shadow = QColor(0x0B, 0x0C, 0x0E);
  scheme.linkVisited = QColor(0xA7, 0x8B, 0xFA);
  return buildPalette(scheme, accentColor);
}

QPalette LumenStyle::standardPalette() const {
  return isDark() ? darkPalette(m_accentColor) : lightPalette(m_accentColor);
}

void LumenStyle::installPalette(bool accentChanged) {
  if (!qApp || !m_paletteInstalled) {
    return;
  }
  const QPalette next = standardPalette();
  const QPalette current = QApplication::palette();
  QPalette merged = next;
  // Roles that no longer match what this style installed were set by the application: keep them
  for (int group = 0; group < QPalette::NColorGroups; group++) {
    const QPalette::ColorGroup colorGroup = QPalette::ColorGroup(group);
    for (int role = 0; role < QPalette::NColorRoles; role++) {
      const QPalette::ColorRole colorRole = QPalette::ColorRole(role);
      if (colorRole == QPalette::NoRole || (accentChanged && isAccentRole(colorRole))) {
        continue;
      }
      const QColor color = current.color(colorGroup, colorRole);
      if (color.rgba() != m_installedPalette.color(colorGroup, colorRole).rgba()) {
        merged.setColor(colorGroup, colorRole, color);
      }
    }
  }
  m_installedPalette = next;
  QApplication::setPalette(merged);
}

void LumenStyle::polish(QApplication* application) {
  QProxyStyle::polish(application);
  if (m_paletteInstalled) {
    installPalette(false);
    return;
  }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  // The application chose its own palette before setting the style
  if (application->testAttribute(Qt::AA_SetPalette)) {
    return;
  }
#endif
  m_installedPalette = standardPalette();
  m_paletteInstalled = true;
  QApplication::setPalette(m_installedPalette);
}

void LumenStyle::unpolish(QApplication* application) {
  m_paletteInstalled = false;
  QProxyStyle::unpolish(application);
}

void LumenStyle::polish(QWidget* widget) {
  QProxyStyle::polish(widget);
  if (wantsHover(widget)) {
    enableHover(widget);
  }
  if (QAbstractItemView* view = qobject_cast<QAbstractItemView*>(widget)) {
    enableHover(view->viewport());
  }
}

void LumenStyle::unpolish(QWidget* widget) {
  restoreHover(widget);
  if (QAbstractItemView* view = qobject_cast<QAbstractItemView*>(widget)) {
    restoreHover(view->viewport());
  }
  QProxyStyle::unpolish(widget);
}

void LumenStyle::animateBusy(const QWidget* widget) const {
  if (!widget) {
    return;
  }
  QWidget* target = const_cast<QWidget*>(widget);
  if (!m_busyWidgets.contains(target)) {
    m_busyWidgets.append(target);
  }
  if (!m_pBusyTimer->isActive()) {
    m_pBusyTimer->start();
  }
}

// ---------------------------------------------------------------------------
// Primitives
// ---------------------------------------------------------------------------

void LumenStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                               const QWidget* widget) const {
  switch (element) {
    case PE_FrameDefaultButton:
    case PE_FrameButtonBevel:
    case PE_FrameButtonTool:
    case PE_FrameStatusBarItem:
    case PE_PanelScrollAreaCorner:
    case PE_IndicatorDockWidgetResizeHandle:
      return;

    case PE_FrameFocusRect:
      // Controls show focus themselves; only the current item of a view needs a marker
      if (qobject_cast<const QAbstractItemView*>(widget) && !(option->state & State_Selected)) {
        fillRounded(painter, option->rect, SMALL_RADIUS, Qt::NoBrush, withAlpha(roleColor(option, QPalette::Highlight), 0.6));
      }
      return;

    case PE_PanelButtonCommand: {
      const QStyleOptionButton* button = qstyleoption_cast<const QStyleOptionButton*>(option);
      const bool isDefault = button && (button->features & QStyleOptionButton::DefaultButton);
      const bool isFlat = button && (button->features & QStyleOptionButton::Flat);
      drawButtonPanel(option, painter, isDefault, isFlat);
      return;
    }

    case PE_PanelButtonTool:
    case PE_PanelButtonBevel:
    case PE_IndicatorButtonDropDown:
      drawToolPanel(option, painter);
      return;

    case PE_PanelLineEdit: {
      const QStyleOptionFrame* frame = qstyleoption_cast<const QStyleOptionFrame*>(option);
      if (frame && frame->lineWidth <= 0) {
        // Frameless edits live inside spin boxes, combo boxes and item editors
        painter->fillRect(option->rect, roleColor(option, QPalette::Base));
        return;
      }
      drawField(option, painter, true);
      return;
    }

    case PE_FrameLineEdit:
      drawField(option, painter, false);
      return;

    case PE_IndicatorCheckBox:
    case PE_IndicatorItemViewItemCheck:
      drawIndicator(option, painter, false);
      return;

    case PE_IndicatorRadioButton:
      drawIndicator(option, painter, true);
      return;

    case PE_IndicatorMenuCheckMark: {
      QRectF box(0, 0, 14, 14);
      box.moveCenter(QRectF(option->rect).center());
      drawCheckMark(painter, box, roleColor(option, QPalette::Text), 2.0);
      return;
    }

    case PE_Frame: {
      const QColor fill = viewportColor(widget);
      const bool focused = (option->state & State_HasFocus) && isEditableText(widget);
      fillRounded(painter, option->rect, VIEW_RADIUS, fill.isValid() ? QBrush(fill) : QBrush(Qt::NoBrush),
                  focused ? roleColor(option, QPalette::Highlight) : borderColor(option), focused ? 2.0 : 1.0);
      return;
    }

    case PE_FrameWindow:
    case PE_FrameDockWidget:
    case PE_FrameMenu: {
      painter->save();
      painter->setPen(element == PE_FrameMenu ? strongBorderColor(option) : borderColor(option));
      painter->setBrush(Qt::NoBrush);
      painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
      painter->restore();
      return;
    }

    case PE_FrameGroupBox: {
      const QStyleOptionFrame* frame = qstyleoption_cast<const QStyleOptionFrame*>(option);
      if (frame && (frame->features & QStyleOptionFrame::Flat)) {
        painter->fillRect(QRect(option->rect.left(), option->rect.top(), option->rect.width(), 1), borderColor(option));
        return;
      }
      fillRounded(painter, option->rect, RADIUS, overlay(option, QPalette::WindowText, 0.45), borderColor(option));
      return;
    }

    case PE_FrameTabWidget:
      fillRounded(painter, option->rect, RADIUS, roleColor(option, QPalette::Base), borderColor(option));
      return;

    case PE_FrameTabBarBase:
      if (const QStyleOptionTabBarBase* base = qstyleoption_cast<const QStyleOptionTabBarBase*>(option)) {
        const QRect r = base->rect;
        QRect line;
        switch (base->shape) {
          case QTabBar::RoundedSouth:
          case QTabBar::TriangularSouth:
            line = QRect(r.left(), r.top(), r.width(), 1);
            break;
          case QTabBar::RoundedWest:
          case QTabBar::TriangularWest:
            line = QRect(r.right(), r.top(), 1, r.height());
            break;
          case QTabBar::RoundedEast:
          case QTabBar::TriangularEast:
            line = QRect(r.left(), r.top(), 1, r.height());
            break;
          default:
            line = QRect(r.left(), r.bottom(), r.width(), 1);
            break;
        }
        painter->fillRect(line, borderColor(option));
        return;
      }
      break;

    case PE_PanelMenu:
      painter->fillRect(option->rect, roleColor(option, QPalette::Base));
      return;

    case PE_PanelMenuBar:
      painter->fillRect(option->rect, roleColor(option, QPalette::Window));
      return;

    case PE_PanelStatusBar:
      painter->fillRect(option->rect, roleColor(option, QPalette::Window));
      painter->fillRect(QRect(option->rect.left(), option->rect.top(), option->rect.width(), 1), borderColor(option));
      return;

    case PE_PanelTipLabel: {
      const QColor base = roleColor(option, QPalette::ToolTipBase);
      painter->fillRect(option->rect, base);
      painter->save();
      painter->setPen(mix(base, roleColor(option, QPalette::ToolTipText), 0.2));
      painter->setBrush(Qt::NoBrush);
      painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
      painter->restore();
      return;
    }

    case PE_PanelItemViewItem:
      drawItemBackground(option, painter, widget, false);
      return;

    case PE_PanelItemViewRow:
      drawItemBackground(option, painter, widget, true);
      return;

    case PE_IndicatorBranch: {
      if (!(option->state & State_Children)) {
        return;
      }
      Qt::ArrowType direction = option->direction == Qt::RightToLeft ? Qt::LeftArrow : Qt::RightArrow;
      if (option->state & State_Open) {
        direction = Qt::DownArrow;
      }
      QRectF box(0, 0, 12, 12);
      box.moveCenter(QRectF(option->rect).center());
      drawChevron(painter, box, direction, dimmed(option, QPalette::Text, QPalette::Base), 8.0, 1.4);
      return;
    }

    case PE_IndicatorHeaderArrow:
      if (const QStyleOptionHeader* header = qstyleoption_cast<const QStyleOptionHeader*>(option)) {
        if (header->sortIndicator == QStyleOptionHeader::None) {
          return;
        }
        const Qt::ArrowType direction =
            header->sortIndicator == QStyleOptionHeader::SortUp ? Qt::UpArrow : Qt::DownArrow;
        drawChevron(painter, option->rect, direction, dimmed(option, QPalette::ButtonText, QPalette::Base), 8.0, 1.4);
        return;
      }
      break;

    case PE_IndicatorArrowUp:
    case PE_IndicatorArrowDown:
    case PE_IndicatorArrowLeft:
    case PE_IndicatorArrowRight:
    case PE_IndicatorSpinUp:
    case PE_IndicatorSpinDown:
    case PE_IndicatorColumnViewArrow: {
      Qt::ArrowType direction = Qt::DownArrow;
      if (element == PE_IndicatorArrowUp || element == PE_IndicatorSpinUp) {
        direction = Qt::UpArrow;
      } else if (element == PE_IndicatorArrowLeft) {
        direction = Qt::LeftArrow;
      } else if (element == PE_IndicatorArrowRight || element == PE_IndicatorColumnViewArrow) {
        direction = Qt::RightArrow;
      }
      const bool spin = element == PE_IndicatorSpinUp || element == PE_IndicatorSpinDown;
      const qreal size = spin ? 7.0 : qBound<qreal>(5.0, qMin(option->rect.width(), option->rect.height()) * 0.6, 9.0);
      drawChevron(painter, option->rect, direction, roleColor(option, QPalette::ButtonText), size);
      return;
    }

    case PE_IndicatorSpinPlus:
    case PE_IndicatorSpinMinus: {
      const QPointF center = QRectF(option->rect).center();
      const qreal half = qBound<qreal>(2.5, qMin(option->rect.width(), option->rect.height()) * 0.25, 4.5);
      painter->save();
      painter->setRenderHint(QPainter::Antialiasing, true);
      QPen pen(roleColor(option, QPalette::ButtonText), 1.5);
      pen.setCapStyle(Qt::RoundCap);
      painter->setPen(pen);
      painter->drawLine(center - QPointF(half, 0), center + QPointF(half, 0));
      if (element == PE_IndicatorSpinPlus) {
        painter->drawLine(center - QPointF(0, half), center + QPointF(0, half));
      }
      painter->restore();
      return;
    }

    case PE_IndicatorTabClose: {
      const bool enabled = option->state & State_Enabled;
      const bool hovered = enabled && (option->state & (State_MouseOver | State_Raised));
      const bool pressed = enabled && (option->state & State_Sunken);
      const qreal size = qMin(option->rect.width(), option->rect.height());
      QRectF box(0, 0, size, size);
      box.moveCenter(QRectF(option->rect).center());
      if (hovered || pressed) {
        fillRounded(painter, box, SMALL_RADIUS, overlay(option, QPalette::WindowText, pressed ? 2.4 : 1.5));
      }
      const QColor color = hovered ? roleColor(option, QPalette::WindowText)
                                   : dimmed(option, QPalette::WindowText, QPalette::Window);
      drawGlyph(painter, box, Glyph::Close, color, 1.3);
      return;
    }

    case PE_IndicatorToolBarHandle: {
      const QRectF r(option->rect);
      const bool horizontal = option->state & State_Horizontal;
      const QColor color = strongBorderColor(option);
      painter->save();
      painter->setRenderHint(QPainter::Antialiasing, true);
      painter->setPen(Qt::NoPen);
      painter->setBrush(color);
      for (int i = -2; i <= 2; i++) {
        for (int j = 0; j < 2; j++) {
          const qreal across = (j - 0.5) * 4.0;
          const qreal along = i * 4.0;
          const QPointF center = horizontal ? r.center() + QPointF(across, along) : r.center() + QPointF(along, across);
          painter->drawEllipse(center, 1.0, 1.0);
        }
      }
      painter->restore();
      return;
    }

    case PE_IndicatorToolBarSeparator: {
      const QRect r = option->rect;
      if (option->state & State_Horizontal) {
        painter->fillRect(QRect(r.center().x(), r.top() + 4, 1, r.height() - 8), borderColor(option));
      } else {
        painter->fillRect(QRect(r.left() + 4, r.center().y(), r.width() - 8, 1), borderColor(option));
      }
      return;
    }

    case PE_IndicatorItemViewItemDrop: {
      const QColor accent = roleColor(option, QPalette::Highlight);
      const QRect r = option->rect;
      if (r.height() == 0 || r.width() == 0) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(QPen(accent, 2.0));
        painter->drawLine(r.topLeft(), r.bottomRight());
        painter->restore();
      } else {
        fillRounded(painter, r, SMALL_RADIUS, Qt::NoBrush, accent, 1.5);
      }
      return;
    }

    default:
      break;
  }
  QProxyStyle::drawPrimitive(element, option, painter, widget);
}

void LumenStyle::drawButtonPanel(const QStyleOption* option, QPainter* painter, bool isDefault, bool isFlat) const {
  const bool enabled = option->state & State_Enabled;
  const bool hovered = enabled && (option->state & State_MouseOver);
  const bool pressed = enabled && (option->state & State_Sunken);
  const bool checked = option->state & State_On;
  const bool dark = isDarkOption(option);
  const QColor accent = roleColor(option, QPalette::Highlight);
  const QColor button = roleColor(option, QPalette::Button);
  const QColor text = roleColor(option, QPalette::ButtonText);

  QColor fill;
  QColor border;
  qreal borderWidth = 1.0;
  if (isDefault && enabled && !checked) {
    fill = pressed ? accentPressed(accent, dark) : hovered ? accentHover(accent, dark) : accent;
    if (hovered || pressed) {
      border = mix(fill, roleColor(option, QPalette::HighlightedText), 0.4);
    }
  } else {
    if (checked) {
      fill = mix(button, accent, dark ? 0.3 : 0.16);
    } else if (isFlat) {
      fill = Qt::transparent;
    } else {
      fill = button;
    }
    if (pressed) {
      fill = mix(isFlat && !checked ? button : fill, text, dark ? 0.12 : 0.08);
    } else if (hovered) {
      fill = isFlat && !checked ? withAlpha(text, dark ? 0.08 : 0.05) : mix(fill, text, dark ? 0.06 : 0.035);
    }
    // The accent border marks hovered, pressed and toggled buttons
    if (enabled && (hovered || pressed || checked)) {
      border = accent;
    } else if (checked) {
      border = mix(button, roleColor(option, QPalette::WindowText), 0.3);
    } else if (!isFlat) {
      border = borderColor(option);
    }
  }

  if (enabled && hasKeyboardFocus(option)) {
    borderWidth = 2.0;
    border = isDefault && !checked ? withAlpha(roleColor(option, QPalette::HighlightedText), 0.8) : accent;
  }
  fillRounded(painter, option->rect, RADIUS, fill, border, borderWidth);
}

void LumenStyle::drawToolPanel(const QStyleOption* option, QPainter* painter) const {
  if (!(option->state & State_AutoRaise)) {
    drawButtonPanel(option, painter, false, false);
    return;
  }
  const bool enabled = option->state & State_Enabled;
  const bool hovered = enabled && (option->state & State_MouseOver);
  const bool pressed = enabled && (option->state & State_Sunken);
  const bool checked = option->state & State_On;
  const bool dark = isDarkOption(option);
  const QColor accent = roleColor(option, QPalette::Highlight);
  // ButtonText rather than WindowText: auto-raise buttons sit on colored bars too (calendar navigation)
  const QColor text = roleColor(option, QPalette::ButtonText);

  QColor fill = Qt::transparent;
  if (pressed) {
    fill = checked ? withAlpha(accent, dark ? 0.42 : 0.28) : withAlpha(text, dark ? 0.16 : 0.11);
  } else if (checked) {
    fill = withAlpha(accent, (dark ? 0.28 : 0.16) + (hovered ? 0.08 : 0.0));
  } else if (hovered) {
    fill = withAlpha(text, dark ? 0.08 : 0.05);
  }

  QColor border;
  qreal borderWidth = 1.0;
  if (enabled && (hovered || pressed || checked)) {
    border = accent;
  } else if (checked) {
    border = withAlpha(accent, 0.4);
  }
  if (enabled && hasKeyboardFocus(option)) {
    border = accent;
    borderWidth = 2.0;
  }
  fillRounded(painter, option->rect, RADIUS, fill, border, borderWidth);
}

void LumenStyle::drawField(const QStyleOption* option, QPainter* painter, bool fill) const {
  const bool enabled = option->state & State_Enabled;
  const bool hovered = enabled && (option->state & State_MouseOver);
  const bool focused = enabled && (option->state & State_HasFocus);

  QColor base = roleColor(option, QPalette::Base);
  if (option->state & State_ReadOnly) {
    base = mix(base, roleColor(option, QPalette::Window), 0.5);
  }
  QColor border = borderColor(option);
  if (focused) {
    border = roleColor(option, QPalette::Highlight);
  } else if (hovered) {
    border = strongBorderColor(option);
  }
  fillRounded(painter, option->rect, RADIUS, fill ? QBrush(base) : QBrush(Qt::NoBrush), border, focused ? 2.0 : 1.0);
}

void LumenStyle::drawIndicator(const QStyleOption* option, QPainter* painter, bool isRadio) const {
  const qreal size = qMin(option->rect.width(), option->rect.height());
  QRectF box(0, 0, size, size);
  box.moveCenter(QRectF(option->rect).center());

  const bool enabled = option->state & State_Enabled;
  const bool hovered = enabled && (option->state & State_MouseOver);
  const bool pressed = enabled && (option->state & State_Sunken);
  const bool partial = !isRadio && (option->state & State_NoChange);
  const bool on = (option->state & State_On) || partial;
  const bool dark = isDarkOption(option);
  const QColor accent = roleColor(option, QPalette::Highlight);

  if (on) {
    QColor fill = pressed ? accentPressed(accent, dark) : hovered ? accentHover(accent, dark) : accent;
    const QColor mark = roleColor(option, QPalette::HighlightedText);
    if (isRadio) {
      // Accent ring around an accent dot, on the normal field background
      const QColor base = roleColor(option, QPalette::Base);
      fillEllipse(painter, box, pressed ? mix(base, accent, 0.15) : base, fill, 1.5);
      const qreal dot = size * (hovered ? 0.27 : 0.24);
      fillEllipse(painter, QRectF(box.center() - QPointF(dot, dot), QSizeF(2 * dot, 2 * dot)), fill);
    } else {
      fillRounded(painter, box, SMALL_RADIUS, fill);
      if (partial) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        QPen pen(mark, 2.0);
        pen.setCapStyle(Qt::RoundCap);
        painter->setPen(pen);
        painter->drawLine(QPointF(box.left() + size * 0.28, box.center().y()),
                          QPointF(box.right() - size * 0.28, box.center().y()));
        painter->restore();
      } else {
        drawCheckMark(painter, box, mark, qMax<qreal>(1.6, size / 9.0));
      }
    }
  } else {
    const QColor base = roleColor(option, QPalette::Base);
    const QColor fill = pressed ? mix(base, accent, 0.15) : base;
    const QColor border = enabled ? ((hovered || pressed) ? accent : strongBorderColor(option)) : borderColor(option);
    if (isRadio) {
      fillEllipse(painter, box, fill, border);
    } else {
      fillRounded(painter, box, SMALL_RADIUS, fill, border);
    }
  }

  if (enabled && hasKeyboardFocus(option)) {
    const QRectF ring = box.adjusted(-3, -3, 3, 3);
    const QColor color = withAlpha(accent, 0.55);
    if (isRadio) {
      fillEllipse(painter, ring, Qt::NoBrush, color, 1.5);
    } else {
      fillRounded(painter, ring, SMALL_RADIUS + 3, Qt::NoBrush, color, 1.5);
    }
  }
}

void LumenStyle::drawItemBackground(const QStyleOption* option, QPainter* painter, const QWidget* widget,
                                    bool isRow) const {
  const QStyleOptionViewItem* item = qstyleoption_cast<const QStyleOptionViewItem*>(option);
  if (!item) {
    QProxyStyle::drawPrimitive(isRow ? PE_PanelItemViewRow : PE_PanelItemViewItem, option, painter, widget);
    return;
  }
  const bool selected = item->state & State_Selected;
  const bool hovered = (item->state & State_Enabled) && (item->state & State_MouseOver);
  /*
    Trees and tables draw the row background under every cell before the delegate paints,
    so hover lives there. Painting it again in the cell background would cover whatever a
    custom delegate drew first, such as its own selection.
  */
  const bool rowBased = qobject_cast<const QTreeView*>(widget) || qobject_cast<const QTableView*>(widget);

  if (!isRow && item->backgroundBrush.style() != Qt::NoBrush) {
    const QPointF origin = painter->brushOrigin();
    painter->setBrushOrigin(item->rect.topLeft());
    painter->fillRect(item->rect, item->backgroundBrush);
    painter->setBrushOrigin(origin);
  }

  QColor fill;
  if (selected && (!isRow || proxy()->styleHint(SH_ItemView_ShowDecorationSelected, option, widget))) {
    fill = selectionColor(option);
    if (hovered) {
      fill = mix(fill, roleColor(option, QPalette::Highlight), 0.08);
    }
  } else if (hovered && (isRow || !rowBased)) {
    fill = rowHoverColor(option);
  } else if (isRow && (item->features & QStyleOptionViewItem::Alternate)) {
    fill = roleColor(option, QPalette::AlternateBase);
  }
  if (!fill.isValid()) {
    return;
  }
  // Lists get rounded pills; tables and trees fill whole cells so rows stay continuous
  if (qobject_cast<const QListView*>(widget)) {
    fillRounded(painter, QRectF(item->rect).adjusted(2, 1, -2, -1), SMALL_RADIUS, fill);
  } else {
    painter->fillRect(item->rect, fill);
  }
}

// ---------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------

void LumenStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                             const QWidget* widget) const {
  switch (element) {
    case CE_PushButtonBevel:
      if (const QStyleOptionButton* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
        proxy()->drawPrimitive(PE_PanelButtonCommand, button, painter, widget);
        if (button->features & QStyleOptionButton::HasMenu) {
          const int indicator = proxy()->pixelMetric(PM_MenuButtonIndicator, button, widget);
          const QRect r = button->rect;
          const QRect arrow = visualRect(button->direction, r,
                                         QRect(r.right() - indicator - 6, r.top(), indicator, r.height()));
          const bool onAccent = (button->features & QStyleOptionButton::DefaultButton) &&
                                (button->state & State_Enabled) && !(button->state & State_On);
          drawChevron(painter, arrow, Qt::DownArrow,
                      roleColor(option, onAccent ? QPalette::HighlightedText : QPalette::ButtonText), 8.0);
        }
        return;
      }
      break;

    case CE_PushButtonLabel:
      if (const QStyleOptionButton* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
        if ((button->features & QStyleOptionButton::DefaultButton) && (button->state & State_Enabled) &&
            !(button->state & State_On)) {
          QStyleOptionButton copy(*button);
          const QColor text = button->palette.color(QPalette::Active, QPalette::HighlightedText);
          copy.palette.setColor(QPalette::Active, QPalette::ButtonText, text);
          copy.palette.setColor(QPalette::Inactive, QPalette::ButtonText, text);
          QProxyStyle::drawControl(element, &copy, painter, widget);
          return;
        }
      }
      break;

    case CE_TabBarTabShape:
      drawTabShape(option, painter);
      return;

    case CE_TabBarTabLabel:
      if (const QStyleOptionTab* tab = qstyleoption_cast<const QStyleOptionTab*>(option)) {
        const bool active = (tab->state & State_Selected) || ((tab->state & State_Enabled) && (tab->state & State_MouseOver));
        if (!active) {
          QStyleOptionTab copy(*tab);
          const QColor text = dimmed(tab, QPalette::WindowText, QPalette::Window);
          for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
            copy.palette.setColor(group, QPalette::WindowText, text);
            copy.palette.setColor(group, QPalette::ButtonText, text);
          }
          QProxyStyle::drawControl(element, &copy, painter, widget);
          return;
        }
      }
      break;

    case CE_MenuItem:
      if (const QStyleOptionMenuItem* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
        if (item->menuItemType == QStyleOptionMenuItem::Normal || item->menuItemType == QStyleOptionMenuItem::DefaultItem ||
            item->menuItemType == QStyleOptionMenuItem::SubMenu ||
            item->menuItemType == QStyleOptionMenuItem::Separator) {
          drawMenuItem(option, painter, widget);
          return;
        }
      }
      break;

    case CE_MenuEmptyArea:
      return;

    case CE_MenuBarItem:
      drawMenuBarItem(option, painter, widget);
      return;

    case CE_MenuBarEmptyArea:
      painter->fillRect(option->rect, roleColor(option, QPalette::Window));
      return;

    case CE_ToolBar:
      painter->fillRect(option->rect, roleColor(option, QPalette::Window));
      return;

    case CE_HeaderSection:
      drawHeaderSection(option, painter);
      return;

    case CE_HeaderEmptyArea: {
      const QRect r = option->rect;
      painter->fillRect(r, mix(roleColor(option, QPalette::Base), roleColor(option, QPalette::Window), 0.5));
      if (option->state & State_Horizontal) {
        painter->fillRect(QRect(r.left(), r.bottom(), r.width(), 1), borderColor(option));
      } else {
        painter->fillRect(QRect(r.right(), r.top(), 1, r.height()), borderColor(option));
      }
      return;
    }

    case CE_ItemViewItem:
      if (const QStyleOptionViewItem* item = qstyleoption_cast<const QStyleOptionViewItem*>(option)) {
        // The selection is a light tint, so selected text keeps the normal text color
        QStyleOptionViewItem copy(*item);
        for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
          copy.palette.setColor(group, QPalette::HighlightedText, copy.palette.color(group, QPalette::Text));
        }
        QProxyStyle::drawControl(element, &copy, painter, widget);
        return;
      }
      break;

    case CE_ProgressBar:
    case CE_ProgressBarGroove:
    case CE_ProgressBarContents:
    case CE_ProgressBarLabel:
      drawProgressBar(element, option, painter, widget);
      return;

    case CE_Splitter: {
      if ((option->state & State_Enabled) && (option->state & State_MouseOver)) {
        const QRectF r(option->rect);
        const QColor accent = roleColor(option, QPalette::Highlight);
        // State_Horizontal: the splitter lays widgets out side by side, so the handle is vertical
        const QRectF line = (option->state & State_Horizontal)
                                ? QRectF(r.center().x() - 1.0, r.top() + 2, 2.0, r.height() - 4)
                                : QRectF(r.left() + 2, r.center().y() - 1.0, r.width() - 4, 2.0);
        fillRounded(painter, line, 1.0, accent);
      }
      return;
    }

    case CE_SizeGrip:
      if (const QStyleOptionSizeGrip* grip = qstyleoption_cast<const QStyleOptionSizeGrip*>(option)) {
        if (grip->corner == Qt::BottomRightCorner || grip->corner == Qt::BottomLeftCorner) {
          const QRect r = grip->rect;
          const bool right = grip->corner == Qt::BottomRightCorner;
          painter->save();
          painter->setRenderHint(QPainter::Antialiasing, true);
          painter->setPen(Qt::NoPen);
          painter->setBrush(strongBorderColor(option));
          for (int row = 0; row < 3; row++) {
            for (int column = 0; column < 3 - row; column++) {
              const qreal x = right ? r.right() - 3 - column * 4 : r.left() + 3 + column * 4;
              const qreal y = r.bottom() - 3 - row * 4;
              painter->drawEllipse(QPointF(x, y), 1.1, 1.1);
            }
          }
          painter->restore();
          return;
        }
      }
      break;

    case CE_RubberBand: {
      const QColor accent = roleColor(option, QPalette::Highlight);
      fillRounded(painter, option->rect, 2.0, withAlpha(accent, 0.18), accent);
      return;
    }

    case CE_FocusFrame:
      return;

    case CE_ShapedFrame:
      if (const QStyleOptionFrame* frame = qstyleoption_cast<const QStyleOptionFrame*>(option)) {
        const QRect r = frame->rect;
        switch (frame->frameShape) {
          case QFrame::HLine:
            painter->fillRect(QRect(r.left(), r.center().y(), r.width(), 1), borderColor(option));
            return;
          case QFrame::VLine:
            painter->fillRect(QRect(r.center().x(), r.top(), 1, r.height()), borderColor(option));
            return;
          case QFrame::Box:
          case QFrame::Panel:
          case QFrame::WinPanel:
            if (frame->lineWidth > 0) {
              painter->save();
              painter->setPen(borderColor(option));
              painter->setBrush(Qt::NoBrush);
              painter->drawRect(r.adjusted(0, 0, -1, -1));
              painter->restore();
            }
            return;
          default:
            break;
        }
      }
      break;

    case CE_DockWidgetTitle:
      if (const QStyleOptionDockWidget* dock = qstyleoption_cast<const QStyleOptionDockWidget*>(option)) {
        if (!dock->verticalTitleBar) {
          painter->fillRect(dock->rect, mix(roleColor(option, QPalette::Window), roleColor(option, QPalette::WindowText),
                                            isDarkOption(option) ? 0.06 : 0.04));
          const QRect textRect = proxy()->subElementRect(SE_DockWidgetTitleBarText, option, widget);
          const QString title = dock->fontMetrics.elidedText(dock->title, Qt::ElideRight, textRect.width());
          proxy()->drawItemText(painter, textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic,
                                dock->palette, dock->state & State_Enabled, title, QPalette::WindowText);
          return;
        }
      }
      break;

    case CE_ToolBoxTabLabel: {
      // Clear the selection bar at the leading edge
      QStyleOptionToolBox copy;
      if (const QStyleOptionToolBox* box = qstyleoption_cast<const QStyleOptionToolBox*>(option)) {
        copy = *box;
      } else {
        break;
      }
      copy.rect = visualRect(option->direction, option->rect, option->rect.adjusted(16, 0, -4, 0));
      QProxyStyle::drawControl(element, &copy, painter, widget);
      return;
    }

    case CE_ToolBoxTabShape: {
      const bool enabled = option->state & State_Enabled;
      const bool hovered = enabled && (option->state & State_MouseOver);
      const bool pressed = enabled && (option->state & State_Sunken);
      const bool selected = option->state & State_Selected;
      const bool dark = isDarkOption(option);
      const QColor button = roleColor(option, QPalette::Button);
      const QColor text = roleColor(option, QPalette::ButtonText);
      QColor fill = button;
      if (pressed) {
        fill = mix(button, text, dark ? 0.12 : 0.08);
      } else if (hovered) {
        fill = mix(button, text, dark ? 0.06 : 0.035);
      }
      const QRectF r = QRectF(option->rect).adjusted(0, 1, 0, -1);
      fillRounded(painter, r, RADIUS, fill, (hovered || pressed) ? roleColor(option, QPalette::Highlight) : borderColor(option));
      if (selected) {
        const QRectF bar = option->direction == Qt::RightToLeft
                               ? QRectF(r.right() - 6 - TAB_BAR_THICKNESS, r.top() + 4, TAB_BAR_THICKNESS, r.height() - 8)
                               : QRectF(r.left() + 6, r.top() + 4, TAB_BAR_THICKNESS, r.height() - 8);
        fillRounded(painter, bar, TAB_BAR_THICKNESS / 2.0, roleColor(option, QPalette::Highlight));
      }
      return;
    }

    default:
      break;
  }
  QProxyStyle::drawControl(element, option, painter, widget);
}

void LumenStyle::drawTabShape(const QStyleOption* option, QPainter* painter) const {
  const QStyleOptionTab* tab = qstyleoption_cast<const QStyleOptionTab*>(option);
  if (!tab) {
    return;
  }
  const bool selected = tab->state & State_Selected;
  const bool hovered = (tab->state & State_Enabled) && (tab->state & State_MouseOver);
  if (!selected && !hovered) {
    return;
  }

  QSizeF size;
  const QTransform transform = tabTransform(tab, &size);
  painter->save();
  painter->setTransform(transform, true);

  if (hovered && !selected) {
    fillRounded(painter, QRectF(2, 4, size.width() - 4, size.height() - 8 - TAB_BAR_THICKNESS), RADIUS,
                overlay(tab, QPalette::WindowText));
  }

  // Accent bar along the edge facing the page; hovered tabs preview it faded
  const QColor accent = roleColor(tab, QPalette::Highlight);
  const qreal inset = qMin<qreal>(12.0, size.width() / 4.0);
  const QRectF bar(inset, size.height() - TAB_BAR_THICKNESS, size.width() - 2 * inset, TAB_BAR_THICKNESS);
  fillRounded(painter, bar, TAB_BAR_THICKNESS / 2.0, selected ? accent : withAlpha(accent, 0.35));
  painter->restore();
}

void LumenStyle::drawMenuItem(const QStyleOption* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionMenuItem* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
  if (!item) {
    return;
  }
  // Combo box popups have no menu margins of their own
  const int inset = qobject_cast<const QMenu*>(widget) ? 0 : MENU_POPUP_INSET;
  const QRect r = item->rect.adjusted(inset, 0, -inset, 0);
  const bool enabled = item->state & State_Enabled;
  const bool selected = enabled && (item->state & State_Selected);
  const QColor text = roleColor(option, QPalette::Text);
  const QColor dimText = dimmed(option, QPalette::Text, QPalette::Base);

  if (item->menuItemType == QStyleOptionMenuItem::Separator) {
    if (item->text.isEmpty()) {
      painter->fillRect(QRect(r.left() + MENU_ITEM_PADDING, r.center().y(), r.width() - 2 * MENU_ITEM_PADDING, 1),
                        borderColor(option));
    } else {
      // Section header
      painter->save();
      painter->setPen(dimText);
      painter->setFont(item->font);
      painter->drawText(r.adjusted(MENU_ITEM_PADDING, 0, -MENU_ITEM_PADDING, 0), Qt::AlignLeft | Qt::AlignVCenter,
                        item->text);
      painter->restore();
    }
    return;
  }

  if (selected) {
    QStyleOption active(*option);
    active.state |= State_Active;
    fillRounded(painter, QRectF(r).adjusted(0, 1, 0, -1), SMALL_RADIUS, selectionColor(&active));
  }

  const int iconColumn = qMax(item->maxIconWidth, proxy()->pixelMetric(PM_SmallIconSize, option, widget));
  const QRect checkRect = visualRect(item->direction, r,
                                     QRect(r.left() + MENU_ITEM_PADDING, r.top(), iconColumn, r.height()));
  const bool checkable = item->checkType != QStyleOptionMenuItem::NotCheckable;
  const QColor accent = roleColor(option, QPalette::Highlight);

  if (!item->icon.isNull()) {
    const int iconSize = proxy()->pixelMetric(PM_SmallIconSize, option, widget);
    const QIcon::Mode mode = !enabled ? QIcon::Disabled : selected ? QIcon::Active : QIcon::Normal;
    QRect iconRect(0, 0, iconSize, iconSize);
    iconRect.moveCenter(checkRect.center());
    if (checkable && item->checked) {
      fillRounded(painter, QRectF(iconRect).adjusted(-3, -3, 3, 3), SMALL_RADIUS, withAlpha(accent, 0.2), accent);
    }
    item->icon.paint(painter, iconRect, Qt::AlignCenter, mode, item->checked ? QIcon::On : QIcon::Off);
  } else if (checkable && item->checked) {
    QRectF mark(0, 0, 14, 14);
    mark.moveCenter(QRectF(checkRect).center());
    const QColor color = enabled && !selected ? accent : text;
    if (item->checkType == QStyleOptionMenuItem::Exclusive) {
      fillEllipse(painter, mark.adjusted(3.5, 3.5, -3.5, -3.5), color);
    } else {
      drawCheckMark(painter, mark, color, 2.0);
    }
  }

  const int textLeft = r.left() + MENU_ITEM_PADDING + iconColumn + 8;
  const int textRight = r.right() - MENU_ITEM_PADDING - MENU_ARROW_COLUMN;
  const QRect textRect = visualRect(item->direction, r, QRect(textLeft, r.top(), textRight - textLeft + 1, r.height()));
  int flags = Qt::AlignVCenter | Qt::TextShowMnemonic | Qt::TextDontClip | Qt::TextSingleLine;
  if (!proxy()->styleHint(SH_UnderlineShortcut, option, widget)) {
    flags |= Qt::TextHideMnemonic;
  }
  QString label = item->text;
  const int tab = label.indexOf(QLatin1Char('\t'));
  painter->save();
  QFont font = item->font;
  if (item->menuItemType == QStyleOptionMenuItem::DefaultItem) {
    font.setBold(true);
  }
  painter->setFont(font);
  if (tab >= 0) {
    painter->setPen(dimText);
    painter->drawText(textRect, flags | Qt::AlignRight, label.mid(tab + 1));
    label = label.left(tab);
  }
  painter->setPen(text);
  painter->drawText(textRect, flags | Qt::AlignLeft, label);
  painter->restore();

  if (item->menuItemType == QStyleOptionMenuItem::SubMenu) {
    const QRect arrowRect = visualRect(item->direction, r,
                                       QRect(textRight + 1, r.top(), MENU_ARROW_COLUMN, r.height()));
    drawChevron(painter, arrowRect, item->direction == Qt::RightToLeft ? Qt::LeftArrow : Qt::RightArrow,
                selected ? text : dimText, 8.0, 1.4);
  }
}

void LumenStyle::drawMenuBarItem(const QStyleOption* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionMenuItem* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
  if (!item) {
    return;
  }
  const QRect r = item->rect;
  const bool enabled = item->state & State_Enabled;
  const bool hovered = enabled && (item->state & State_Selected);
  const bool open = enabled && (item->state & State_Sunken);
  painter->fillRect(r, roleColor(option, QPalette::Window));
  if (hovered || open) {
    const QColor fill = open ? withAlpha(roleColor(option, QPalette::Highlight), isDarkOption(option) ? 0.3 : 0.16)
                             : overlay(option, QPalette::WindowText, 1.4);
    fillRounded(painter, QRectF(r).adjusted(1, 3, -1, -3), SMALL_RADIUS, fill);
  }

  int flags = Qt::AlignCenter | Qt::TextShowMnemonic | Qt::TextDontClip | Qt::TextSingleLine;
  if (!proxy()->styleHint(SH_UnderlineShortcut, option, widget)) {
    flags |= Qt::TextHideMnemonic;
  }
  if (item->text.isEmpty() && !item->icon.isNull()) {
    item->icon.paint(painter, r, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
    return;
  }
  proxy()->drawItemText(painter, r, flags, item->palette, enabled, item->text, QPalette::WindowText);
}

void LumenStyle::drawHeaderSection(const QStyleOption* option, QPainter* painter) const {
  const QStyleOptionHeader* header = qstyleoption_cast<const QStyleOptionHeader*>(option);
  if (!header) {
    return;
  }
  const QRect r = header->rect;
  const bool enabled = header->state & State_Enabled;
  painter->fillRect(r, mix(roleColor(option, QPalette::Base), roleColor(option, QPalette::Window), 0.5));
  if (enabled && (header->state & State_Sunken)) {
    painter->fillRect(r, overlay(option, QPalette::WindowText, 2.0));
  } else if (enabled && (header->state & State_MouseOver)) {
    painter->fillRect(r, overlay(option, QPalette::WindowText));
  }

  const QColor border = borderColor(option);
  if (header->orientation == Qt::Horizontal) {
    painter->fillRect(QRect(r.left(), r.bottom(), r.width(), 1), border);
    if (header->position != QStyleOptionHeader::End && header->position != QStyleOptionHeader::OnlyOneSection) {
      const int x = header->direction == Qt::RightToLeft ? r.left() : r.right();
      painter->fillRect(QRect(x, r.top() + 6, 1, r.height() - 12), border);
    }
  } else {
    painter->fillRect(QRect(r.right(), r.top(), 1, r.height()), border);
    if (header->position != QStyleOptionHeader::End && header->position != QStyleOptionHeader::OnlyOneSection) {
      painter->fillRect(QRect(r.left() + 4, r.bottom(), r.width() - 8, 1), border);
    }
  }
}

void LumenStyle::drawProgressBar(ControlElement element, const QStyleOption* option, QPainter* painter,
                                 const QWidget* widget) const {
  const QStyleOptionProgressBar* bar = qstyleoption_cast<const QStyleOptionProgressBar*>(option);
  if (!bar) {
    QProxyStyle::drawControl(element, option, painter, widget);
    return;
  }
  const bool horizontal = isHorizontal(bar);

  switch (element) {
    case CE_ProgressBar: {
      QStyleOptionProgressBar part(*bar);
      part.rect = proxy()->subElementRect(SE_ProgressBarGroove, bar, widget);
      proxy()->drawControl(CE_ProgressBarGroove, &part, painter, widget);
      part.rect = proxy()->subElementRect(SE_ProgressBarContents, bar, widget);
      proxy()->drawControl(CE_ProgressBarContents, &part, painter, widget);
      if (hasProgressLabel(bar)) {
        part.rect = proxy()->subElementRect(SE_ProgressBarLabel, bar, widget);
        proxy()->drawControl(CE_ProgressBarLabel, &part, painter, widget);
      }
      return;
    }

    case CE_ProgressBarGroove: {
      const QRectF track = progressTrack(bar->rect, horizontal);
      fillRounded(painter, track, PROGRESS_THICKNESS / 2.0, trackColor(option));
      return;
    }

    case CE_ProgressBarContents: {
      const QRectF track = progressTrack(bar->rect, horizontal);
      const QColor accent = roleColor(option, QPalette::Highlight);
      const qreal length = horizontal ? track.width() : track.height();
      bool reversed = bar->invertedAppearance;
      if (horizontal && bar->direction == Qt::RightToLeft) {
        reversed = !reversed;
      }

      if (bar->minimum == bar->maximum) {
        // Busy: a segment sweeping across the track
        animateBusy(widget);
        const qreal segment = length * 0.3;
        const qreal phase = qreal(m_clock.elapsed() % BUSY_CYCLE_MS) / BUSY_CYCLE_MS;
        const qreal start = -segment + (length + segment) * phase;
        QPainterPath clip;
        clip.addRoundedRect(track, PROGRESS_THICKNESS / 2.0, PROGRESS_THICKNESS / 2.0);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setClipPath(clip, Qt::IntersectClip);
        const QRectF chunk = horizontal ? QRectF(track.left() + start, track.top(), segment, track.height())
                                        : QRectF(track.left(), track.bottom() - start - segment, track.width(), segment);
        fillRounded(painter, chunk, PROGRESS_THICKNESS / 2.0, accent);
        painter->restore();
        return;
      }

      const qreal range = qreal(bar->maximum) - bar->minimum;
      const qreal fraction = qBound<qreal>(0.0, (qreal(bar->progress) - bar->minimum) / range, 1.0);
      if (fraction <= 0.0) {
        return;
      }
      const qreal filled = qMax(PROGRESS_THICKNESS, length * fraction);
      QRectF chunk;
      if (horizontal) {
        chunk = reversed ? QRectF(track.right() - filled, track.top(), filled, track.height())
                         : QRectF(track.left(), track.top(), filled, track.height());
      } else {
        // Vertical bars fill from the bottom unless inverted
        chunk = reversed ? QRectF(track.left(), track.top(), track.width(), filled)
                         : QRectF(track.left(), track.bottom() - filled, track.width(), filled);
      }
      fillRounded(painter, chunk, PROGRESS_THICKNESS / 2.0, accent);
      return;
    }

    case CE_ProgressBarLabel:
      if (hasProgressLabel(bar)) {
        proxy()->drawItemText(painter, bar->rect, Qt::AlignRight | Qt::AlignVCenter, bar->palette,
                              bar->state & State_Enabled, bar->text, QPalette::WindowText);
      }
      return;

    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Complex controls
// ---------------------------------------------------------------------------

void LumenStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex* option, QPainter* painter,
                                    const QWidget* widget) const {
  switch (control) {
    case CC_ToolButton:
      drawToolButton(option, painter, widget);
      return;
    case CC_ComboBox:
      drawComboBox(option, painter, widget);
      return;
    case CC_SpinBox:
      drawSpinBox(option, painter, widget);
      return;
    case CC_ScrollBar:
      drawScrollBar(option, painter, widget);
      return;
    case CC_Slider:
      drawSlider(option, painter, widget);
      return;
    case CC_Dial:
      drawDial(option, painter);
      return;
    case CC_TitleBar:
      drawTitleBar(option, painter, widget);
      return;
    case CC_GroupBox:
      drawGroupBox(option, painter, widget);
      return;
    default:
      break;
  }
  QProxyStyle::drawComplexControl(control, option, painter, widget);
}

void LumenStyle::drawToolButton(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionToolButton* tool = qstyleoption_cast<const QStyleOptionToolButton*>(option);
  if (!tool) {
    QProxyStyle::drawComplexControl(CC_ToolButton, option, painter, widget);
    return;
  }
  const QRect button = proxy()->subControlRect(CC_ToolButton, tool, SC_ToolButton, widget);
  const QRect menu = proxy()->subControlRect(CC_ToolButton, tool, SC_ToolButtonMenu, widget);
  const bool split = (tool->subControls & SC_ToolButtonMenu) && menu.isValid();
  const bool sunken = tool->state & State_Sunken;
  const bool buttonDown = sunken && (!split || (tool->activeSubControls & SC_ToolButton));
  const bool menuDown = sunken && split && !buttonDown;
  const bool menuArrow = !split && (tool->features & QStyleOptionToolButton::HasMenu) &&
                         !(tool->features & QStyleOptionToolButton::MenuButtonPopup);

  // One panel spans both parts of a split button, with the pressed part shaded
  QStyleOptionToolButton panel(*tool);
  panel.rect = split ? button.united(menu) : button;
  panel.state &= ~State_Sunken;
  if (!split && buttonDown) {
    panel.state |= State_Sunken;
  }
  if (split && sunken) {
    panel.state |= State_MouseOver;
  }
  proxy()->drawPrimitive(PE_PanelButtonTool, &panel, painter, widget);

  const bool panelVisible = !(tool->state & State_AutoRaise) ||
                            ((tool->state & State_Enabled) && (tool->state & (State_MouseOver | State_Sunken))) ||
                            (tool->state & State_On);
  if (split) {
    if (buttonDown || menuDown) {
      fillRounded(painter, QRectF(buttonDown ? button : menu).adjusted(2, 2, -2, -2), SMALL_RADIUS,
                  overlay(option, QPalette::ButtonText, 2.0));
    }
    if (panelVisible) {
      const int x = tool->direction == Qt::RightToLeft ? menu.right() : menu.left();
      painter->fillRect(QRect(x, menu.top() + 6, 1, menu.height() - 12), borderColor(option));
    }
    drawChevron(painter, menu, Qt::DownArrow, roleColor(option, QPalette::ButtonText), 8.0);
  } else if (menuArrow) {
    const QRect arrow = visualRect(tool->direction, button,
                                   QRect(button.right() - MENU_ARROW_COLUMN, button.top(), MENU_ARROW_COLUMN - 2, button.height()));
    drawChevron(painter, arrow, Qt::DownArrow, roleColor(option, QPalette::ButtonText), 7.0, 1.4);
  }

  QStyleOptionToolButton label(*tool);
  label.state &= ~State_Sunken;
  if (buttonDown) {
    label.state |= State_Sunken;
  }
  const int margin = proxy()->pixelMetric(PM_DefaultFrameWidth, option, widget);
  label.rect = button.adjusted(margin, margin, -margin, -margin);
  if (menuArrow) {
    label.rect = visualRect(tool->direction, button, label.rect.adjusted(0, 0, -MENU_ARROW_COLUMN + margin + 2, 0));
  }
  proxy()->drawControl(CE_ToolButtonLabel, &label, painter, widget);
}

void LumenStyle::drawComboBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionComboBox* combo = qstyleoption_cast<const QStyleOptionComboBox*>(option);
  if (!combo) {
    QProxyStyle::drawComplexControl(CC_ComboBox, option, painter, widget);
    return;
  }
  const bool enabled = combo->state & State_Enabled;
  const bool hovered = enabled && (combo->state & State_MouseOver);
  const QRect arrow = proxy()->subControlRect(CC_ComboBox, combo, SC_ComboBoxArrow, widget);

  if (combo->editable) {
    if (combo->frame) {
      drawField(option, painter, true);
    } else {
      painter->fillRect(combo->rect, roleColor(option, QPalette::Base));
    }
    if (hovered && (combo->activeSubControls & SC_ComboBoxArrow)) {
      fillRounded(painter, QRectF(arrow).adjusted(3, 3, -3, -3), SMALL_RADIUS, overlay(option, QPalette::Text, 1.4));
    }
    drawChevron(painter, arrow, Qt::DownArrow, roleColor(option, QPalette::Text), 8.0);
    return;
  }

  // Fixed lists look like buttons; an open popup keeps the accent border
  QStyleOption panel(*option);
  panel.state &= ~State_On;
  if (enabled && (combo->state & State_On)) {
    panel.state |= State_MouseOver;
  }
  if (combo->frame) {
    drawButtonPanel(&panel, painter, false, false);
  } else if (hovered) {
    fillRounded(painter, combo->rect, RADIUS, overlay(option, QPalette::ButtonText));
  }
  drawChevron(painter, arrow, Qt::DownArrow, roleColor(option, QPalette::ButtonText), 8.0);
}

void LumenStyle::drawSpinBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionSpinBox* spin = qstyleoption_cast<const QStyleOptionSpinBox*>(option);
  if (!spin) {
    QProxyStyle::drawComplexControl(CC_SpinBox, option, painter, widget);
    return;
  }
  if (spin->frame && (spin->subControls & SC_SpinBoxFrame)) {
    drawField(option, painter, true);
  } else {
    painter->fillRect(spin->rect, roleColor(option, QPalette::Base));
  }
  if (spin->buttonSymbols == QAbstractSpinBox::NoButtons) {
    return;
  }

  const bool enabled = spin->state & State_Enabled;
  const struct {
    SubControl control;
    QAbstractSpinBox::StepEnabledFlag step;
    PrimitiveElement arrow;
    PrimitiveElement sign;
  } parts[2] = {{SC_SpinBoxUp, QAbstractSpinBox::StepUpEnabled, PE_IndicatorSpinUp, PE_IndicatorSpinPlus},
                {SC_SpinBoxDown, QAbstractSpinBox::StepDownEnabled, PE_IndicatorSpinDown, PE_IndicatorSpinMinus}};
  for (const auto& part : parts) {
    if (!(spin->subControls & part.control)) {
      continue;
    }
    const QRect r = proxy()->subControlRect(CC_SpinBox, spin, part.control, widget);
    const bool stepEnabled = enabled && (spin->stepEnabled & part.step);
    const bool active = stepEnabled && (spin->activeSubControls & part.control);
    if (active && (spin->state & (State_MouseOver | State_Sunken))) {
      const qreal strength = (spin->state & State_Sunken) ? 2.4 : 1.4;
      fillRounded(painter, QRectF(r).adjusted(2, 1, -2, -1), SMALL_RADIUS, overlay(option, QPalette::Text, strength));
    }
    QStyleOption glyph(*option);
    glyph.rect = r;
    if (!stepEnabled) {
      glyph.state &= ~State_Enabled;
    }
    glyph.palette.setCurrentColorGroup(stepEnabled ? QPalette::Active : QPalette::Disabled);
    const bool plusMinus = spin->buttonSymbols == QAbstractSpinBox::PlusMinus;
    proxy()->drawPrimitive(plusMinus ? part.sign : part.arrow, &glyph, painter, widget);
  }
}

void LumenStyle::drawScrollBar(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionSlider* bar = qstyleoption_cast<const QStyleOptionSlider*>(option);
  if (!bar) {
    QProxyStyle::drawComplexControl(CC_ScrollBar, option, painter, widget);
    return;
  }
  const bool horizontal = bar->orientation == Qt::Horizontal;
  const bool enabled = bar->state & State_Enabled;
  const bool hovered = enabled && (bar->state & State_MouseOver);
  const bool pressed = enabled && (bar->state & State_Sunken) && (bar->activeSubControls & SC_ScrollBarSlider);
  const bool sliderHovered = hovered && (bar->activeSubControls & SC_ScrollBarSlider);

  const QRect groove = proxy()->subControlRect(CC_ScrollBar, bar, SC_ScrollBarGroove, widget);
  if (hovered || pressed) {
    const QRectF track = QRectF(groove).adjusted(1, 1, -1, -1);
    fillRounded(painter, track, (horizontal ? track.height() : track.width()) / 2.0,
                overlay(option, QPalette::WindowText, 0.8));
  }
  if (bar->minimum == bar->maximum) {
    return;
  }

  const QRect slider = proxy()->subControlRect(CC_ScrollBar, bar, SC_ScrollBarSlider, widget);
  // The handle thickens while the pointer is over the bar
  const qreal thickness = (hovered || pressed) ? 8.0 : 6.0;
  const QRectF r(slider);
  const QRectF handle = horizontal
                            ? QRectF(r.left() + 2, r.center().y() - thickness / 2.0, r.width() - 4, thickness)
                            : QRectF(r.center().x() - thickness / 2.0, r.top() + 2, thickness, r.height() - 4);
  QColor color = neutral(option, 0.34, 0.38);
  if (pressed) {
    color = neutral(option, 0.58, 0.62);
  } else if (sliderHovered) {
    color = neutral(option, 0.46, 0.5);
  }
  if (!enabled) {
    color = borderColor(option);
  }
  fillRounded(painter, handle, thickness / 2.0, color);
}

void LumenStyle::drawSlider(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionSlider* slider = qstyleoption_cast<const QStyleOptionSlider*>(option);
  if (!slider) {
    QProxyStyle::drawComplexControl(CC_Slider, option, painter, widget);
    return;
  }
  const bool horizontal = slider->orientation == Qt::Horizontal;
  const bool enabled = slider->state & State_Enabled;
  const bool dark = isDarkOption(option);
  const QRect handle = proxy()->subControlRect(CC_Slider, slider, SC_SliderHandle, widget);
  const QRect groove = proxy()->subControlRect(CC_Slider, slider, SC_SliderGroove, widget);
  const QColor accent = roleColor(option, QPalette::Highlight);

  // Tick marks
  if (slider->tickPosition != QSlider::NoTicks && (slider->subControls & SC_SliderTickmarks)) {
    int interval = slider->tickInterval > 0 ? slider->tickInterval : slider->pageStep;
    if (interval <= 0) {
      interval = qMax(1, slider->singleStep);
    }
    const int length = SLIDER_LENGTH;
    const int span = (horizontal ? slider->rect.width() : slider->rect.height()) - length;
    const QColor tick = strongBorderColor(option);
    for (qint64 value = slider->minimum; value <= slider->maximum; value += interval) {
      const int pos = sliderPositionFromValue(slider->minimum, slider->maximum, int(value), span, slider->upsideDown) +
                      length / 2;
      if (horizontal) {
        const int x = slider->rect.left() + pos;
        if (slider->tickPosition & QSlider::TicksAbove) {
          painter->fillRect(QRect(x, handle.top() - 6, 1, 4), tick);
        }
        if (slider->tickPosition & QSlider::TicksBelow) {
          painter->fillRect(QRect(x, handle.bottom() + 3, 1, 4), tick);
        }
      } else {
        const int y = slider->rect.top() + pos;
        if (slider->tickPosition & QSlider::TicksLeft) {
          painter->fillRect(QRect(handle.left() - 6, y, 4, 1), tick);
        }
        if (slider->tickPosition & QSlider::TicksRight) {
          painter->fillRect(QRect(handle.right() + 3, y, 4, 1), tick);
        }
      }
    }
  }

  // Track, inset so its ends sit under the handle center at the extremes
  const qreal half = SLIDER_LENGTH / 2.0;
  QRectF track = QRectF(groove);
  track = horizontal ? track.adjusted(half, 0, -half, 0) : track.adjusted(0, half, 0, -half);
  fillRounded(painter, track, GROOVE_THICKNESS / 2.0, trackColor(option));

  // Filled part, from the minimum end to the handle
  QStyleOptionSlider minimumOption(*slider);
  minimumOption.sliderPosition = slider->minimum;
  const QPointF start = QRectF(proxy()->subControlRect(CC_Slider, &minimumOption, SC_SliderHandle, widget)).center();
  const QPointF end = QRectF(handle).center();
  const QRectF filled = horizontal ? QRectF(QPointF(qMin(start.x(), end.x()), track.top()),
                                      QPointF(qMax(start.x(), end.x()), track.bottom()))
                             : QRectF(QPointF(track.left(), qMin(start.y(), end.y())),
                                      QPointF(track.right(), qMax(start.y(), end.y())));
  fillRounded(painter, filled, GROOVE_THICKNESS / 2.0, enabled ? accent : strongBorderColor(option));

  // Handle: a ring with an accent dot that grows on hover
  const bool hovered = enabled && (slider->state & State_MouseOver) && (slider->activeSubControls & SC_SliderHandle);
  const bool pressed = enabled && (slider->state & State_Sunken) && (slider->activeSubControls & SC_SliderHandle);
  QRectF knob(0, 0, SLIDER_LENGTH, SLIDER_LENGTH);
  knob.moveCenter(QRectF(handle).center());
  const QColor ring = hovered || pressed ? accent : strongBorderColor(option);
  fillEllipse(painter, knob, roleColor(option, dark ? QPalette::Button : QPalette::Base), ring);
  const qreal dot = pressed ? 4.0 : hovered ? 5.5 : 4.5;
  fillEllipse(painter, QRectF(knob.center() - QPointF(dot, dot), QSizeF(2 * dot, 2 * dot)),
              enabled ? accent : strongBorderColor(option));
  if (enabled && hasKeyboardFocus(option)) {
    fillEllipse(painter, knob.adjusted(-3, -3, 3, 3), Qt::NoBrush, withAlpha(accent, 0.55), 1.5);
  }
}

void LumenStyle::drawDial(const QStyleOptionComplex* option, QPainter* painter) const {
  const QStyleOptionSlider* dial = qstyleoption_cast<const QStyleOptionSlider*>(option);
  if (!dial) {
    return;
  }
  const bool enabled = dial->state & State_Enabled;
  const bool hovered = enabled && (dial->state & State_MouseOver);
  const QColor accent = roleColor(option, QPalette::Highlight);
  const qreal side = qMin(dial->rect.width(), dial->rect.height()) - 4.0;
  if (side < 16.0) {
    return;
  }
  QRectF bounds(0, 0, side, side);
  bounds.moveCenter(QRectF(dial->rect).center());

  // Angles as QDial uses them: counter-clockwise from 3 o'clock, values run clockwise
  const qreal startAngle = dial->dialWrapping ? 270.0 : 240.0;
  const qreal spanAngle = dial->dialWrapping ? -360.0 : -300.0;
  const qreal range = qreal(dial->maximum) - dial->minimum;
  const qreal fraction = range > 0 ? qBound<qreal>(0.0, (qreal(dial->sliderPosition) - dial->minimum) / range, 1.0) : 0.0;

  const qreal penWidth = qMax<qreal>(3.0, side / 16.0);
  const QRectF arc = bounds.adjusted(penWidth / 2.0, penWidth / 2.0, -penWidth / 2.0, -penWidth / 2.0);
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  QPen pen(trackColor(option), penWidth);
  pen.setCapStyle(Qt::RoundCap);
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);
  painter->drawArc(arc, qRound(startAngle * 16), qRound(spanAngle * 16));
  if (fraction > 0.0) {
    pen.setColor(enabled ? accent : strongBorderColor(option));
    painter->setPen(pen);
    painter->drawArc(arc, qRound(startAngle * 16), qRound(spanAngle * fraction * 16));
  }
  painter->restore();

  // Knob with a dot pointing at the value
  const qreal gap = penWidth + qMax<qreal>(3.0, side / 14.0);
  const QRectF knob = bounds.adjusted(gap, gap, -gap, -gap);
  fillEllipse(painter, knob, roleColor(option, QPalette::Button), hovered ? accent : borderColor(option));
  const qreal angle = qDegreesToRadians(startAngle + spanAngle * fraction);
  const qreal radius = knob.width() / 2.0 - qMax<qreal>(5.0, knob.width() / 7.0);
  const QPointF dotCenter = knob.center() + QPointF(qCos(angle) * radius, -qSin(angle) * radius);
  const qreal dot = qMax<qreal>(2.0, knob.width() / 18.0);
  fillEllipse(painter, QRectF(dotCenter - QPointF(dot, dot), QSizeF(2 * dot, 2 * dot)),
              enabled ? accent : strongBorderColor(option));
  if (enabled && hasKeyboardFocus(option)) {
    fillEllipse(painter, knob.adjusted(-2, -2, 2, 2), Qt::NoBrush, withAlpha(accent, 0.55), 1.5);
  }
}

void LumenStyle::drawGroupBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionGroupBox* box = qstyleoption_cast<const QStyleOptionGroupBox*>(option);
  if (!box) {
    QProxyStyle::drawComplexControl(CC_GroupBox, option, painter, widget);
    return;
  }
  if (box->subControls & SC_GroupBoxFrame) {
    QStyleOptionFrame frame;
    frame.QStyleOption::operator=(*box);
    frame.features = box->features;
    frame.lineWidth = box->lineWidth;
    frame.midLineWidth = box->midLineWidth;
    frame.rect = proxy()->subControlRect(CC_GroupBox, box, SC_GroupBoxFrame, widget);
    proxy()->drawPrimitive(PE_FrameGroupBox, &frame, painter, widget);
  }
  if ((box->subControls & SC_GroupBoxLabel) && !box->text.isEmpty()) {
    const QRect label = proxy()->subControlRect(CC_GroupBox, box, SC_GroupBoxLabel, widget);
    int flags = Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic | Qt::TextSingleLine;
    if (!proxy()->styleHint(SH_UnderlineShortcut, option, widget)) {
      flags |= Qt::TextHideMnemonic;
    }
    painter->save();
    painter->setFont(groupTitleFont(widget));
    painter->setPen(roleColor(option, QPalette::WindowText));
    painter->drawText(label, flags, box->text);
    painter->restore();
  }
  if (box->subControls & SC_GroupBoxCheckBox) {
    QStyleOptionButton check;
    check.QStyleOption::operator=(*box);
    check.rect = proxy()->subControlRect(CC_GroupBox, box, SC_GroupBoxCheckBox, widget);
    if (!(box->activeSubControls & (SC_GroupBoxCheckBox | SC_GroupBoxLabel))) {
      check.state &= ~(State_MouseOver | State_Sunken);
    }
    proxy()->drawPrimitive(PE_IndicatorCheckBox, &check, painter, widget);
  }
}

void LumenStyle::drawTitleBar(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const {
  const QStyleOptionTitleBar* title = qstyleoption_cast<const QStyleOptionTitleBar*>(option);
  if (!title) {
    QProxyStyle::drawComplexControl(CC_TitleBar, option, painter, widget);
    return;
  }
  const bool active = title->state & State_Active;
  const QColor window = roleColor(option, QPalette::Window);
  const QColor text = roleColor(option, QPalette::WindowText);
  painter->fillRect(title->rect, active ? mix(window, text, isDarkOption(option) ? 0.08 : 0.06) : window);

  if (title->subControls & SC_TitleBarLabel) {
    const QRect labelRect = proxy()->subControlRect(CC_TitleBar, title, SC_TitleBarLabel, widget);
    painter->save();
    painter->setPen(active ? text : dimmed(option, QPalette::WindowText, QPalette::Window));
    const QString label = painter->fontMetrics().elidedText(title->text, Qt::ElideRight, labelRect.width());
    painter->drawText(labelRect.adjusted(4, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, label);
    painter->restore();
  }

  if ((title->subControls & SC_TitleBarSysMenu) && (title->titleBarFlags & Qt::WindowSystemMenuHint) &&
      !title->icon.isNull()) {
    const QRect iconRect = proxy()->subControlRect(CC_TitleBar, title, SC_TitleBarSysMenu, widget);
    title->icon.paint(painter, iconRect.adjusted(2, 2, -2, -2));
  }

  const Qt::WindowFlags flags = title->titleBarFlags;
  const bool minimized = title->titleBarState & Qt::WindowMinimized;
  const bool maximized = title->titleBarState & Qt::WindowMaximized;
  const struct {
    SubControl control;
    Glyph glyph;
    bool shown;
  } buttons[] = {
      {SC_TitleBarCloseButton, Glyph::Close, bool(flags & Qt::WindowSystemMenuHint)},
      {SC_TitleBarMaxButton, Glyph::Maximize, (flags & Qt::WindowMaximizeButtonHint) && !maximized},
      {SC_TitleBarNormalButton, Glyph::Restore,
       (minimized && (flags & Qt::WindowMinimizeButtonHint)) || (maximized && (flags & Qt::WindowMaximizeButtonHint))},
      {SC_TitleBarMinButton, Glyph::Minimize, (flags & Qt::WindowMinimizeButtonHint) && !minimized},
      {SC_TitleBarShadeButton, Glyph::ChevronUp, (flags & Qt::WindowShadeButtonHint) && !minimized},
      {SC_TitleBarUnshadeButton, Glyph::ChevronDown, (flags & Qt::WindowShadeButtonHint) && minimized},
      {SC_TitleBarContextHelpButton, Glyph::Help, bool(flags & Qt::WindowContextHelpButtonHint)},
  };
  for (const auto& button : buttons) {
    if (!button.shown || !(title->subControls & button.control)) {
      continue;
    }
    const QRect r = proxy()->subControlRect(CC_TitleBar, title, button.control, widget);
    if (!r.isValid()) {
      continue;
    }
    const bool current = title->activeSubControls & button.control;
    const bool pressed = current && (title->state & State_Sunken);
    const bool hovered = current && (title->state & State_MouseOver);
    if (pressed || hovered) {
      fillRounded(painter, QRectF(r).adjusted(1, 1, -1, -1), SMALL_RADIUS,
                  overlay(option, QPalette::WindowText, pressed ? 2.4 : 1.5));
    }
    QRectF glyph(0, 0, 14, 14);
    glyph.moveCenter(QRectF(r).center());
    drawGlyph(painter, glyph, button.glyph, active ? text : dimmed(option, QPalette::WindowText, QPalette::Window), 1.3);
  }
}

// ---------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------

QRect LumenStyle::subControlRect(ComplexControl control, const QStyleOptionComplex* option, SubControl subControl,
                                 const QWidget* widget) const {
  switch (control) {
    case CC_ComboBox:
      if (const QStyleOptionComboBox* combo = qstyleoption_cast<const QStyleOptionComboBox*>(option)) {
        const QRect r = combo->rect;
        const int frame = combo->frame ? FRAME_WIDTH : 0;
        QRect result;
        switch (subControl) {
          case SC_ComboBoxFrame:
          case SC_ComboBoxListBoxPopup:
            result = r;
            break;
          case SC_ComboBoxArrow:
            result = QRect(r.right() - ARROW_AREA + 1, r.top(), ARROW_AREA, r.height());
            break;
          case SC_ComboBoxEditField: {
            const int left = combo->editable ? frame + 4 : FIELD_PADDING + 2;
            result = QRect(r.left() + left, r.top() + frame, r.width() - left - ARROW_AREA, r.height() - 2 * frame);
            break;
          }
          default:
            return QProxyStyle::subControlRect(control, option, subControl, widget);
        }
        return visualRect(combo->direction, r, result);
      }
      break;

    case CC_SpinBox:
      if (const QStyleOptionSpinBox* spin = qstyleoption_cast<const QStyleOptionSpinBox*>(option)) {
        const QRect r = spin->rect;
        const int frame = spin->frame ? FRAME_WIDTH : 0;
        const int buttons = spin->buttonSymbols == QAbstractSpinBox::NoButtons ? 0 : SPIN_AREA;
        const QRect area(r.right() - frame - buttons + 1, r.top() + frame, buttons, r.height() - 2 * frame);
        QRect result;
        switch (subControl) {
          case SC_SpinBoxFrame:
            result = r;
            break;
          case SC_SpinBoxUp:
            result = buttons ? QRect(area.left(), area.top(), area.width(), area.height() / 2) : QRect();
            break;
          case SC_SpinBoxDown:
            result = buttons ? QRect(area.left(), area.top() + area.height() / 2, area.width(),
                                     area.height() - area.height() / 2)
                             : QRect();
            break;
          case SC_SpinBoxEditField:
            result = QRect(r.left() + frame + 4, r.top() + frame, r.width() - 2 * frame - 4 - buttons,
                           r.height() - 2 * frame);
            break;
          default:
            return QProxyStyle::subControlRect(control, option, subControl, widget);
        }
        return result.isValid() ? visualRect(spin->direction, r, result) : result;
      }
      break;

    case CC_ScrollBar:
      if (const QStyleOptionSlider* bar = qstyleoption_cast<const QStyleOptionSlider*>(option)) {
        // No arrow buttons: the whole bar is the groove
        const QRect groove = bar->rect;
        const bool horizontal = bar->orientation == Qt::Horizontal;
        const int length = horizontal ? groove.width() : groove.height();
        const qint64 range = qint64(bar->maximum) - bar->minimum;
        int sliderLength = length;
        if (range > 0) {
          const int minimum = proxy()->pixelMetric(PM_ScrollBarSliderMin, bar, widget);
          sliderLength = int(qint64(length) * bar->pageStep / (range + bar->pageStep));
          sliderLength = qBound(qMin(minimum, length), sliderLength, length);
        }
        const int start = sliderPositionFromValue(bar->minimum, bar->maximum, bar->sliderPosition,
                                                  length - sliderLength, bar->upsideDown);
        const auto along = [&](int from, int size) {
          return horizontal ? QRect(groove.left() + from, groove.top(), size, groove.height())
                            : QRect(groove.left(), groove.top() + from, groove.width(), size);
        };
        QRect result;
        switch (subControl) {
          case SC_ScrollBarGroove:
            result = groove;
            break;
          case SC_ScrollBarSlider:
            result = along(start, sliderLength);
            break;
          case SC_ScrollBarSubPage:
            result = along(0, start);
            break;
          case SC_ScrollBarAddPage:
            result = along(start + sliderLength, length - start - sliderLength);
            break;
          default:
            return QRect();
        }
        return visualRect(bar->direction, bar->rect, result);
      }
      break;

    case CC_GroupBox:
      if (const QStyleOptionGroupBox* box = qstyleoption_cast<const QStyleOptionGroupBox*>(option)) {
        // Title row above the frame, rather than set into its border
        const QRect r = box->rect;
        const bool hasTitle = (box->subControls & SC_GroupBoxLabel) && !box->text.isEmpty();
        const bool checkable = box->subControls & SC_GroupBoxCheckBox;
        const QFontMetrics metrics(groupTitleFont(widget));
        const int titleHeight = (hasTitle || checkable) ? qMax(metrics.height(), checkable ? INDICATOR_SIZE : 0) : 0;
        const int gap = titleHeight > 0 ? 6 : 0;
        const QRect frame(r.left(), r.top() + titleHeight + gap, r.width(), r.height() - titleHeight - gap);
        const int indicator = checkable ? INDICATOR_SIZE + proxy()->pixelMetric(PM_CheckBoxLabelSpacing) : 0;
        const int textWidth = hasTitle ? metrics.horizontalAdvance(box->text) + 2 : 0;
        const int titleWidth = indicator + textWidth;
        int x = r.left() + 2;
        if (box->textAlignment & Qt::AlignHCenter) {
          x = r.left() + (r.width() - titleWidth) / 2;
        } else if (box->textAlignment & Qt::AlignRight) {
          x = r.right() - titleWidth - 1;
        }
        QRect result;
        switch (subControl) {
          case SC_GroupBoxFrame:
            result = frame;
            break;
          case SC_GroupBoxContents:
            result = (box->features & QStyleOptionFrame::Flat) ? frame.adjusted(0, 1, 0, 0) : frame.adjusted(1, 1, -1, -1);
            break;
          case SC_GroupBoxCheckBox:
            result = QRect(x, r.top() + (titleHeight - INDICATOR_SIZE) / 2, INDICATOR_SIZE, INDICATOR_SIZE);
            break;
          case SC_GroupBoxLabel:
            result = QRect(x + indicator, r.top(), textWidth, titleHeight);
            break;
          default:
            return QProxyStyle::subControlRect(control, option, subControl, widget);
        }
        return visualRect(box->direction, r, result);
      }
      break;

    case CC_Slider:
      if (const QStyleOptionSlider* slider = qstyleoption_cast<const QStyleOptionSlider*>(option)) {
        const QRect r = slider->rect;
        const bool horizontal = slider->orientation == Qt::Horizontal;
        const int thickness = proxy()->pixelMetric(PM_SliderControlThickness, slider, widget);
        const int span = (horizontal ? r.width() : r.height()) - SLIDER_LENGTH;
        const int pos = sliderPositionFromValue(slider->minimum, slider->maximum, slider->sliderPosition, span,
                                                slider->upsideDown);
        // Leave room on the side that has tick marks
        int center = horizontal ? r.center().y() : r.center().x();
        const bool before = slider->tickPosition & QSlider::TicksAbove;
        const bool after = slider->tickPosition & QSlider::TicksBelow;
        if (before && !after) {
          center += SLIDER_TICK_SHIFT;
        } else if (after && !before) {
          center -= SLIDER_TICK_SHIFT;
        }
        QRect result;
        switch (subControl) {
          case SC_SliderHandle:
            result = horizontal ? QRect(r.left() + pos, center - thickness / 2, SLIDER_LENGTH, thickness)
                                : QRect(center - thickness / 2, r.top() + pos, thickness, SLIDER_LENGTH);
            break;
          case SC_SliderGroove:
            result = horizontal ? QRect(r.left(), center - GROOVE_THICKNESS / 2, r.width(), GROOVE_THICKNESS)
                                : QRect(center - GROOVE_THICKNESS / 2, r.top(), GROOVE_THICKNESS, r.height());
            break;
          case SC_SliderTickmarks:
            result = r;
            break;
          default:
            return QProxyStyle::subControlRect(control, option, subControl, widget);
        }
        return visualRect(slider->direction, r, result);
      }
      break;

    default:
      break;
  }
  return QProxyStyle::subControlRect(control, option, subControl, widget);
}

QRect LumenStyle::subElementRect(SubElement element, const QStyleOption* option, const QWidget* widget) const {
  switch (element) {
    case SE_ProgressBarGroove:
    case SE_ProgressBarContents:
    case SE_ProgressBarLabel:
      if (const QStyleOptionProgressBar* bar = qstyleoption_cast<const QStyleOptionProgressBar*>(option)) {
        // The label sits beside the track instead of on top of it
        if (!hasProgressLabel(bar)) {
          return element == SE_ProgressBarLabel ? QRect() : bar->rect;
        }
        const QFontMetrics& metrics = bar->fontMetrics;
        const int labelWidth = qMax(metrics.horizontalAdvance(QStringLiteral("100%")),
                                    metrics.horizontalAdvance(bar->text)) + 10;
        const QRect r = bar->rect;
        const QRect result = element == SE_ProgressBarLabel
                                 ? QRect(r.right() - labelWidth + 1, r.top(), labelWidth, r.height())
                                 : QRect(r.left(), r.top(), r.width() - labelWidth, r.height());
        return visualRect(bar->direction, r, result);
      }
      break;

    case SE_LineEditContents: {
      QRect r = QProxyStyle::subElementRect(element, option, widget);
      const QStyleOptionFrame* frame = qstyleoption_cast<const QStyleOptionFrame*>(option);
      if (frame && frame->lineWidth > 0) {
        r.adjust(4, 0, -4, 0);
      }
      return r;
    }

    default:
      break;
  }
  return QProxyStyle::subElementRect(element, option, widget);
}

QSize LumenStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size,
                                   const QWidget* widget) const {
  switch (type) {
    case CT_PushButton:
      if (const QStyleOptionButton* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
        int width = size.width() + 2 * BUTTON_PADDING;
        if (!button->text.isEmpty()) {
          width = qMax(width, BUTTON_MIN_WIDTH);
        }
        return QSize(width, qMax(size.height() + 12, CONTROL_HEIGHT));
      }
      break;

    case CT_ToolButton:
      if (const QStyleOptionToolButton* tool = qstyleoption_cast<const QStyleOptionToolButton*>(option)) {
        int width = size.width() + 12;
        if ((tool->features & QStyleOptionToolButton::HasMenu) &&
            !(tool->features & QStyleOptionToolButton::MenuButtonPopup)) {
          width += MENU_ARROW_COLUMN - 2;
        }
        return QSize(width, size.height() + 10);
      }
      break;

    case CT_ComboBox:
      return QSize(size.width() + 2 * FIELD_PADDING + ARROW_AREA + 4, qMax(size.height() + 10, CONTROL_HEIGHT));

    case CT_LineEdit: {
      const QSize base = QProxyStyle::sizeFromContents(type, option, size, widget);
      const QStyleOptionFrame* frame = qstyleoption_cast<const QStyleOptionFrame*>(option);
      if (frame && frame->lineWidth > 0) {
        return QSize(base.width() + 8, qMax(base.height(), CONTROL_HEIGHT));
      }
      return base;
    }

    case CT_SpinBox: {
      const QSize base = QProxyStyle::sizeFromContents(type, option, size, widget);
      return QSize(base.width() + 8, qMax(base.height(), CONTROL_HEIGHT));
    }

    case CT_CheckBox:
    case CT_RadioButton: {
      const QSize base = QProxyStyle::sizeFromContents(type, option, size, widget);
      return QSize(base.width(), qMax(base.height(), 22));
    }

    case CT_MenuItem:
      if (const QStyleOptionMenuItem* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
        if (item->menuItemType == QStyleOptionMenuItem::Separator) {
          return QSize(size.width(), item->text.isEmpty() ? 9 : MENU_ITEM_HEIGHT);
        }
        const int iconColumn = qMax(item->maxIconWidth, proxy()->pixelMetric(PM_SmallIconSize, option, widget));
        QSize contents = size;
        if (!qobject_cast<const QMenu*>(widget)) {
          // Combo box popups pass the view's size, not the item's
          contents = QSize(item->fontMetrics.horizontalAdvance(item->text), item->fontMetrics.height());
        }
        int width = MENU_ITEM_PADDING + iconColumn + 8 + contents.width() + MENU_ARROW_COLUMN + MENU_ITEM_PADDING;
        if (item->text.contains(QLatin1Char('\t'))) {
          width += MENU_SHORTCUT_GAP;
        }
        if (!qobject_cast<const QMenu*>(widget)) {
          width += 2 * MENU_POPUP_INSET;
        }
        return QSize(width, qMax(contents.height() + 8, MENU_ITEM_HEIGHT));
      }
      break;

    case CT_MenuBarItem:
      return QSize(size.width() + 16, qMax(size.height() + 10, 28));

    case CT_TabBarTab:
      if (const QStyleOptionTab* tab = qstyleoption_cast<const QStyleOptionTab*>(option)) {
        const QSize base = QProxyStyle::sizeFromContents(type, option, size, widget);
        if (isVerticalTab(tab->shape)) {
          return QSize(qMax(base.width(), TAB_MIN_EXTENT), base.height());
        }
        return QSize(base.width(), qMax(base.height(), TAB_MIN_EXTENT));
      }
      break;

    case CT_HeaderSection: {
      const QSize base = QProxyStyle::sizeFromContents(type, option, size, widget);
      return QSize(base.width(), qMax(base.height(), 30));
    }

    case CT_ItemViewItem: {
      const QSize base = QProxyStyle::sizeFromContents(type, option, size, widget);
      return QSize(base.width(), qMax(base.height(), 26));
    }

    default:
      break;
  }
  return QProxyStyle::sizeFromContents(type, option, size, widget);
}

int LumenStyle::pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const {
  switch (metric) {
    case PM_DefaultFrameWidth:
    case PM_ComboBoxFrameWidth:
    case PM_SpinBoxFrameWidth:
      return FRAME_WIDTH;
    case PM_ButtonMargin:
      return 10;
    case PM_ButtonDefaultIndicator:
    case PM_ButtonShiftHorizontal:
    case PM_ButtonShiftVertical:
      return 0;
    case PM_MenuButtonIndicator:
      return 18;
    case PM_IndicatorWidth:
    case PM_IndicatorHeight:
    case PM_ExclusiveIndicatorWidth:
    case PM_ExclusiveIndicatorHeight:
      return INDICATOR_SIZE;
    case PM_CheckBoxLabelSpacing:
    case PM_RadioButtonLabelSpacing:
      return 8;
    case PM_ScrollBarExtent:
      return SCROLLBAR_EXTENT;
    case PM_ScrollBarSliderMin:
      return SCROLLBAR_MIN_SLIDER;
    case PM_SliderThickness:
      return 22;
    case PM_SliderLength:
    case PM_SliderControlThickness:
      return SLIDER_LENGTH;
    case PM_SliderTickmarkOffset:
      return 4;
    case PM_TabBarTabHSpace:
      return 28;
    case PM_TabBarTabVSpace:
      return 16;
    case PM_TabBarTabShiftHorizontal:
    case PM_TabBarTabShiftVertical:
    case PM_TabBarTabOverlap:
      return 0;
    case PM_TabBarBaseOverlap:
    case PM_TabBarBaseHeight:
      return 1;
    case PM_TabBarScrollButtonWidth:
      return 24;
    case PM_TabCloseIndicatorWidth:
    case PM_TabCloseIndicatorHeight:
      return 18;
    case PM_MenuHMargin:
    case PM_MenuVMargin:
      return 4;
    case PM_MenuPanelWidth:
      return 1;
    case PM_MenuBarPanelWidth:
      return 0;
    case PM_MenuBarItemSpacing:
      return 2;
    case PM_MenuBarHMargin:
      return 4;
    case PM_MenuBarVMargin:
      return 2;
    case PM_ToolBarFrameWidth:
      return 0;
    case PM_ToolBarItemMargin:
    case PM_ToolBarItemSpacing:
      return 2;
    case PM_ToolBarHandleExtent:
      return 10;
    case PM_ToolBarSeparatorExtent:
      return 9;
    case PM_ToolBarIconSize:
      return 20;
    case PM_SplitterWidth:
      return 6;
    case PM_DockWidgetTitleMargin:
      return 6;
    case PM_DockWidgetFrameWidth:
      return 1;
    case PM_ToolTipLabelFrameWidth:
      return 5;
    case PM_HeaderMargin:
      return 6;
    case PM_TreeViewIndentation:
      return 20;
    case PM_FocusFrameHMargin:
    case PM_FocusFrameVMargin:
      return 2;
    default:
      break;
  }
  return QProxyStyle::pixelMetric(metric, option, widget);
}

int LumenStyle::styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget,
                          QStyleHintReturn* returnData) const {
  switch (hint) {
    case SH_DialogButtonBox_ButtonsHaveIcons:
    case SH_EtchDisabledText:
    case SH_DitherDisabledText:
    case SH_ScrollView_FrameOnlyAroundContents:
    case SH_Menu_FlashTriggeredItem:
      return 0;
    case SH_ItemView_ShowDecorationSelected:
    case SH_ComboBox_Popup:
    case SH_ComboBox_ListMouseTracking:
    case SH_Menu_MouseTracking:
    case SH_MenuBar_MouseTracking:
    case SH_ScrollBar_MiddleClickAbsolutePosition:
    case SH_ToolBox_SelectedPageTitleBold:
      return 1;
    case SH_ComboBox_PopupFrameStyle:
      return QFrame::Box | QFrame::Plain;
    case SH_Menu_SubMenuPopupDelay:
      return 150;
    case SH_Slider_AbsoluteSetButtons:
      return Qt::LeftButton;
    case SH_Slider_PageSetButtons:
      return Qt::MiddleButton;
    case SH_TabBar_Alignment:
      return Qt::AlignLeft;
    case SH_TabBar_ElideMode:
      return Qt::ElideRight;
    case SH_ToolTipLabel_Opacity:
      return 255;
    case SH_Table_GridLineColor:
      if (option) {
        return int(borderColor(option).rgba());
      }
      break;
    default:
      break;
  }
  return QProxyStyle::styleHint(hint, option, widget, returnData);
}

QIcon LumenStyle::standardIcon(StandardPixmap standardIcon, const QStyleOption* option, const QWidget* widget) const {
  Qt::LayoutDirection direction = QApplication::layoutDirection();
  if (option) {
    direction = option->direction;
  } else if (widget) {
    direction = widget->layoutDirection();
  }
  const bool rtl = direction == Qt::RightToLeft;
  switch (standardIcon) {
    case SP_TitleBarCloseButton:
    case SP_DockWidgetCloseButton:
      return QIcon(new GlyphIconEngine(Glyph::Close));
    case SP_TitleBarNormalButton:
      return QIcon(new GlyphIconEngine(Glyph::Restore));
    case SP_TitleBarMinButton:
      return QIcon(new GlyphIconEngine(Glyph::Minimize));
    case SP_TitleBarMaxButton:
      return QIcon(new GlyphIconEngine(Glyph::Maximize));
    case SP_TitleBarContextHelpButton:
      return QIcon(new GlyphIconEngine(Glyph::Help));
    case SP_LineEditClearButton:
      return QIcon(new GlyphIconEngine(Glyph::Clear));
    case SP_ArrowLeft:
      return QIcon(new GlyphIconEngine(Glyph::ChevronLeft));
    case SP_ArrowRight:
      return QIcon(new GlyphIconEngine(Glyph::ChevronRight));
    case SP_ArrowUp:
      return QIcon(new GlyphIconEngine(Glyph::ChevronUp));
    case SP_ArrowDown:
      return QIcon(new GlyphIconEngine(Glyph::ChevronDown));
    case SP_ArrowBack:
      return QIcon(new GlyphIconEngine(rtl ? Glyph::ChevronRight : Glyph::ChevronLeft));
    case SP_ArrowForward:
      return QIcon(new GlyphIconEngine(rtl ? Glyph::ChevronLeft : Glyph::ChevronRight));
    case SP_ToolBarHorizontalExtensionButton:
      return QIcon(new GlyphIconEngine(rtl ? Glyph::DoubleLeft : Glyph::DoubleRight));
    case SP_ToolBarVerticalExtensionButton:
      return QIcon(new GlyphIconEngine(Glyph::DoubleDown));
    default:
      break;
  }
  return QProxyStyle::standardIcon(standardIcon, option, widget);
}

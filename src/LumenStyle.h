#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QList>
#include <QPalette>
#include <QPointer>
#include <QProxyStyle>

class QTimer;

/*
  LumenStyle: a palette-driven QProxyStyle built on Fusion. Works with Qt 5.12+ and Qt 6.

  Every color comes from the widget palette, so applications restyle it with
  QApplication::setPalette() or QWidget::setPalette(). Highlight is the accent:
  hovered and toggled buttons get an accent border, and the current tab an accent
  bar along the edge facing its page. Light or dark is read from the Window color.

  When set as the application style, it installs its own light or dark palette,
  unless the application already set a palette (Qt 6).
*/
class LumenStyle : public QProxyStyle {
  Q_OBJECT

public:
  enum class Theme { System, Light, Dark };

  explicit LumenStyle(Theme theme = Theme::System, const QColor& accentColor = QColor());

  Theme theme() const;
  void setTheme(Theme theme);

  QColor accentColor() const;
  void setAccentColor(const QColor& color);

  // Resolved theme, taking the system color scheme into account
  bool isDark() const;

  static QPalette lightPalette(const QColor& accentColor = QColor());
  static QPalette darkPalette(const QColor& accentColor = QColor());

  QPalette standardPalette() const override;

  using QProxyStyle::polish;
  using QProxyStyle::unpolish;
  void polish(QApplication* application) override;
  void unpolish(QApplication* application) override;
  void polish(QWidget* widget) override;
  void unpolish(QWidget* widget) override;

  void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                     const QWidget* widget = nullptr) const override;
  void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                   const QWidget* widget = nullptr) const override;
  void drawComplexControl(ComplexControl control, const QStyleOptionComplex* option, QPainter* painter,
                          const QWidget* widget = nullptr) const override;

  QRect subControlRect(ComplexControl control, const QStyleOptionComplex* option, SubControl subControl,
                       const QWidget* widget = nullptr) const override;
  QRect subElementRect(SubElement element, const QStyleOption* option,
                       const QWidget* widget = nullptr) const override;
  QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size,
                         const QWidget* widget = nullptr) const override;

  int pixelMetric(PixelMetric metric, const QStyleOption* option = nullptr,
                  const QWidget* widget = nullptr) const override;
  int styleHint(StyleHint hint, const QStyleOption* option = nullptr, const QWidget* widget = nullptr,
                QStyleHintReturn* returnData = nullptr) const override;
  QIcon standardIcon(StandardPixmap standardIcon, const QStyleOption* option = nullptr,
                     const QWidget* widget = nullptr) const override;

private:
  void installPalette(bool accentChanged);
  void animateBusy(const QWidget* widget) const;

  void drawButtonPanel(const QStyleOption* option, QPainter* painter, bool isDefault, bool isFlat) const;
  void drawToolPanel(const QStyleOption* option, QPainter* painter) const;
  void drawField(const QStyleOption* option, QPainter* painter, bool fill) const;
  void drawIndicator(const QStyleOption* option, QPainter* painter, bool isRadio) const;
  void drawItemBackground(const QStyleOption* option, QPainter* painter, const QWidget* widget, bool isRow) const;
  void drawTabShape(const QStyleOption* option, QPainter* painter) const;
  void drawMenuItem(const QStyleOption* option, QPainter* painter, const QWidget* widget) const;
  void drawMenuBarItem(const QStyleOption* option, QPainter* painter, const QWidget* widget) const;
  void drawHeaderSection(const QStyleOption* option, QPainter* painter) const;
  void drawProgressBar(ControlElement element, const QStyleOption* option, QPainter* painter,
                       const QWidget* widget) const;
  void drawToolButton(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const;
  void drawComboBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const;
  void drawSpinBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const;
  void drawScrollBar(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const;
  void drawSlider(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const;
  void drawDial(const QStyleOptionComplex* option, QPainter* painter) const;
  void drawGroupBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const;
  void drawTitleBar(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const;

  Theme m_theme;
  QColor m_accentColor;
  // The palette this style last installed, to tell its colors from ones the application set
  QPalette m_installedPalette;
  bool m_paletteInstalled;
  bool m_systemIsDark;

  QTimer* m_pBusyTimer;
  QElapsedTimer m_clock;
  mutable QList<QPointer<QWidget>> m_busyWidgets;
};

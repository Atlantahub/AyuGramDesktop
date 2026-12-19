// Kuromi & Cumora live-reloaded UI effects engine.
#pragma once

#include "crl/crl_time.h"

#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

class PeerData;

namespace AyuUi::KuromiFx {

struct SenderOriginStyle {
	bool enabled = true;
	bool headerOutsideBubble = true;
	bool showDcFallback = true;
	bool pillStyle = true;
	QColor fg;
	QColor bg;
	QColor border;
};

struct TranslateButtonStyle {
	float64 idleOpacity = 0.62;
	float64 hoverOpacity = 0.96;
	int gap = 10;
	int radius = 12;
	QColor bg;
	QColor bgActive;
	QColor border;
	QColor borderActive;
	QColor textColor;
	QColor textColorActive;
	QString labelTranslate;
	QString labelOriginal;
};

[[nodiscard]] bool IsEnabled();
[[nodiscard]] bool IsDark();
[[nodiscard]] QString ConfigPath();
void ReloadConfigNow();

[[nodiscard]] TranslateButtonStyle CurrentTranslateButtonStyle();
[[nodiscard]] int TranslateButtonGap();

[[nodiscard]] SenderOriginStyle CurrentSenderOriginStyle();
[[nodiscard]] int SenderHeaderOutsideGap();
[[nodiscard]] QString SenderOriginLabel(PeerData *peer);
[[nodiscard]] int SenderOriginWidth(const QString &label);
void PaintSenderOrigin(
	QPainter &p,
	int x,
	int y,
	int availableWidth,
	int rowHeight,
	const QString &label);

[[nodiscard]] QPainterPath DialogRowCardPath(QRect geometry, bool narrow);

void PaintDialogRowCard(
	QPainter &p,
	QRect geometry,
	bool active,
	bool selected,
	bool narrow);

void PaintComposerGlow(
	QPainter &p,
	QRect full,
	bool roundedMode,
	int radius,
	bool focused,
	crl::time elapsedMs);

void PaintMessageBubbleOverlay(
	QPainter &p,
	QRect geometry,
	int radiusTopLeft,
	int radiusTopRight,
	int radiusBottomLeft,
	int radiusBottomRight,
	bool outbg,
	bool isPattern,
	bool isPartialSlice);

void PaintTranslateBarBackground(
	QPainter &p,
	QRect rect,
	bool active);

void PaintTopBarAccent(
	QPainter &p,
	QRect rect);

} // namespace AyuUi::KuromiFx

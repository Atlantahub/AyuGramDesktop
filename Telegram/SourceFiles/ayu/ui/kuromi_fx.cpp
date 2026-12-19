// Kuromi & Cumora live-reloaded UI effects engine.
#include "ayu/ui/kuromi_fx.h"

#include "apiwrap.h"
#include "ayu/ayu_settings.h"
#include "base/weak_ptr.h"
#include "countries/countries_instance.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "settings.h"
#include "styles/style_chat.h"
#include "ui/image/image_location.h"
#include "ui/painter.h"
#include "window/themes/window_theme.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QFileSystemWatcher>
#include <QtCore/QHash>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QTimer>
#include <QtGui/QBrush>
#include <QtGui/QColor>
#include <QtGui/QConicalGradient>
#include <QtGui/QLinearGradient>
#include <QtGui/QPen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <cmath>
#include <deque>
#include <memory>
#include <unordered_set>
#include <variant>
#include <vector>

namespace AyuUi::KuromiFx {
namespace {

enum class GlowMode {
	SoftHalo,
	ConicSpin,
	None,
};

struct LiveUiConfig {
	QString preset = u"cumora-light"_q;
	bool autoThemeSync = true;
	bool enabled = true;

	// Dialog row card
	qreal cardRadius = 10.;
	qreal cardInsetX = 8.;
	qreal cardInsetY = 2.;
	QColor activeBgStart = QColor(0xea, 0xf3, 0xff);
	QColor activeBgEnd = QColor(0xea, 0xf3, 0xff);
	QColor activeBorder = QColor(0xc9, 0xe0, 0xff, 242);
	QColor hoverBg = QColor(0xf1, 0xf5, 0xfa, 217);
	QColor hoverBorder = QColor(0xe2, 0xea, 0xf3, 217);
	bool showLeftBar = false;
	QColor leftBarTop = QColor(0x3b, 0x82, 0xf6);
	QColor leftBarBottom = QColor(0x60, 0xa5, 0xfa);

	// Bubble overlay
	QColor inBorder = QColor(0xe4, 0xec, 0xf5, 230);
	QColor outBorder = QColor(0xcd, 0xe0, 0xfb, 230);
	qreal outSheenOpacity = 0.0;
	qreal borderWidth = 1.0;

	// Composer card
	QColor composerBg = QColor(0xff, 0xff, 0xff, 245);
	QColor composerIdleBorder = QColor(0xdc, 0xe4, 0xef, 242);
	GlowMode glowMode = GlowMode::SoftHalo;
	QColor glowColor1 = QColor(0x93, 0xc5, 0xfd);
	QColor glowColor2 = QColor(0xbf, 0xdb, 0xfe);
	QColor glowColor3 = QColor(0x60, 0xa5, 0xfa);
	double glowSpeed = 0.06;
	qreal composerRadius = 14.;

	// Top bar
	qreal topBarSheenOpacity = 0.0;
	QColor topBarHairline1 = QColor(0xe8, 0xed, 0xf3);
	QColor topBarHairline2 = QColor(0xe8, 0xed, 0xf3);
	qreal topBarHairlineOpacity = 0.95;

	// Translate bar
	QColor tbarIdle = QColor(0xf6, 0xf9, 0xfc);
	QColor tbarActive = QColor(0xee, 0xf5, 0xff);
	QColor tbarAccentLeft = QColor(0x60, 0xa5, 0xfa);
	QColor tbarAccentRight = QColor(0x3b, 0x82, 0xf6);

	// Hover translate button
	TranslateButtonStyle translateButton;

	// Sender registration origin badge
	SenderOriginStyle senderOrigin;
};

[[nodiscard]] QColor WithAlpha(QColor c, qreal alpha) {
	if (!c.isValid()) {
		return c;
	}
	c.setAlpha(std::clamp(int(std::lround(alpha * 255.)), 0, 255));
	return c;
}

[[nodiscard]] QColor ParseHex(
		const QJsonObject &obj,
		const char *key,
		QColor fallback,
		qreal alphaOverride = -1.) {
	const auto val = obj.value(QLatin1String(key));
	if (!val.isString()) {
		return (alphaOverride >= 0.) ? WithAlpha(fallback, alphaOverride) : fallback;
	}
	auto parsed = QColor(val.toString().trimmed());
	if (!parsed.isValid()) {
		return (alphaOverride >= 0.) ? WithAlpha(fallback, alphaOverride) : fallback;
	}
	if (alphaOverride >= 0.) {
		parsed = WithAlpha(parsed, alphaOverride);
	}
	return parsed;
}

[[nodiscard]] double ParseDouble(
		const QJsonObject &obj,
		const char *key,
		double fallback,
		double lo,
		double hi) {
	const auto val = obj.value(QLatin1String(key));
	if (!val.isDouble()) {
		return fallback;
	}
	return std::clamp(val.toDouble(fallback), lo, hi);
}

[[nodiscard]] bool ParseBool(
		const QJsonObject &obj,
		const char *key,
		bool fallback) {
	const auto val = obj.value(QLatin1String(key));
	return val.isBool() ? val.toBool(fallback) : fallback;
}

[[nodiscard]] LiveUiConfig MakeCumoraLightDefaults() {
	LiveUiConfig c;
	c.preset = u"cumora-light"_q;
	c.translateButton = TranslateButtonStyle{
		.idleOpacity = 0.62,
		.hoverOpacity = 0.96,
		.gap = 10,
		.radius = 12,
		.bg = QColor(0xff, 0xff, 0xff, 224),
		.bgActive = QColor(0xea, 0xf3, 0xff, 242),
		.border = QColor(0xcb, 0xd8, 0xe8, 225),
		.borderActive = QColor(0x93, 0xc5, 0xfd, 245),
		.textColor = QColor(0x47, 0x55, 0x69),
		.textColorActive = QColor(0x25, 0x63, 0xeb),
		.labelTranslate = u"\u7ffb\u8bd1"_q,
		.labelOriginal = u"\u539f\u6587"_q,
	};
	c.senderOrigin = SenderOriginStyle{
		.enabled = true,
		.headerOutsideBubble = true,
		.showDcFallback = true,
		.pillStyle = true,
		.fg = QColor(0x54, 0x66, 0x7d),
		.bg = QColor(0xe9, 0xf0, 0xf9, 235),
		.border = QColor(0xd5, 0xe2, 0xf2, 217),
	};
	return c;
}

[[nodiscard]] LiveUiConfig MakeKuromiLightDefaults() {
	LiveUiConfig c;
	c.preset = u"kuromi-light"_q;
	c.cardRadius = 12.;
	c.cardInsetX = 5.;
	c.cardInsetY = 2.;
	c.activeBgStart = QColor(0xec, 0xe3, 0xfc);
	c.activeBgEnd = QColor(0xf5, 0xe8, 0xfa);
	c.activeBorder = QColor(0xcf, 0xb9, 0xf5, 235);
	c.hoverBg = QColor(0xef, 0xe9, 0xfa, 198);
	c.hoverBorder = QColor(0xdc, 0xd0, 0xf2, 204);
	c.showLeftBar = false;
	c.leftBarTop = QColor(0x7c, 0x4d, 0xdb);
	c.leftBarBottom = QColor(0xc9, 0x54, 0x92);
	c.inBorder = QColor(0xe2, 0xd7, 0xf3, 230);
	c.outBorder = QColor(0xd2, 0xc0, 0xf2, 230);
	c.outSheenOpacity = 0.28;
	c.composerBg = QColor(0xff, 0xff, 0xff, 242);
	c.composerIdleBorder = QColor(0xdd, 0xd2, 0xf0, 230);
	c.glowMode = GlowMode::ConicSpin;
	c.glowColor1 = QColor(0x62, 0x46, 0xa8);
	c.glowColor2 = QColor(0x9b, 0x6b, 0xf2);
	c.glowColor3 = QColor(0xe0, 0x5c, 0x9e);
	c.glowSpeed = 0.085;
	c.composerRadius = 14.;
	c.topBarSheenOpacity = 0.16;
	c.topBarHairline1 = QColor(0x7c, 0x4d, 0xdb);
	c.topBarHairline2 = QColor(0xc9, 0x54, 0x92);
	c.topBarHairlineOpacity = 0.35;
	c.tbarIdle = QColor(0xf6, 0xf1, 0xfc);
	c.tbarActive = QColor(0xef, 0xe7, 0xfc);
	c.tbarAccentLeft = QColor(0x7c, 0x4d, 0xdb);
	c.tbarAccentRight = QColor(0xc9, 0x54, 0x92);
	c.translateButton = TranslateButtonStyle{
		.idleOpacity = 0.62,
		.hoverOpacity = 0.96,
		.gap = 10,
		.radius = 12,
		.bg = QColor(0xff, 0xff, 0xff, 224),
		.bgActive = QColor(0xec, 0xe5, 0xf9, 242),
		.border = QColor(0xcb, 0xb8, 0xec, 220),
		.borderActive = QColor(0x9b, 0x6b, 0xf2, 245),
		.textColor = QColor(0x5b, 0x3f, 0xa6),
		.textColorActive = QColor(0x4a, 0x31, 0x8a),
		.labelTranslate = u"\u7ffb\u8bd1"_q,
		.labelOriginal = u"\u539f\u6587"_q,
	};
	c.senderOrigin = SenderOriginStyle{
		.enabled = true,
		.headerOutsideBubble = true,
		.showDcFallback = true,
		.pillStyle = true,
		.fg = QColor(0x63, 0x48, 0x9e),
		.bg = QColor(0xef, 0xe8, 0xfb, 235),
		.border = QColor(0xd7, 0xc5, 0xf4, 217),
	};
	return c;
}

[[nodiscard]] LiveUiConfig MakeKuromiDarkDefaults() {
	LiveUiConfig c;
	c.preset = u"kuromi-dark"_q;
	c.cardRadius = 12.;
	c.cardInsetX = 5.;
	c.cardInsetY = 2.;
	c.activeBgStart = QColor(0x3d, 0x2a, 0x66);
	c.activeBgEnd = QColor(0x2b, 0x1f, 0x4a);
	c.activeBorder = QColor(0xc4, 0xa3, 0xff, 82);
	c.hoverBg = QColor(0x94, 0x76, 0xe0, 38);
	c.hoverBorder = QColor(0xc4, 0xa3, 0xff, 46);
	c.showLeftBar = false;
	c.leftBarTop = QColor(0xc4, 0xa3, 0xff);
	c.leftBarBottom = QColor(0xf4, 0x72, 0xb6);
	c.inBorder = QColor(0xeb, 0xe2, 0xff, 36);
	c.outBorder = QColor(0xc4, 0xa3, 0xff, 64);
	c.outSheenOpacity = 0.34;
	c.composerBg = QColor(0x20, 0x1c, 0x2b, 235);
	c.composerIdleBorder = QColor(0xeb, 0xe2, 0xff, 36);
	c.glowMode = GlowMode::ConicSpin;
	c.glowColor1 = QColor(0x82, 0x62, 0xd1);
	c.glowColor2 = QColor(0xc4, 0xa3, 0xff);
	c.glowColor3 = QColor(0xf4, 0x72, 0xb6);
	c.glowSpeed = 0.085;
	c.composerRadius = 14.;
	c.topBarSheenOpacity = 0.08;
	c.topBarHairline1 = QColor(0xc4, 0xa3, 0xff);
	c.topBarHairline2 = QColor(0xf4, 0x72, 0xb6);
	c.topBarHairlineOpacity = 0.34;
	c.tbarIdle = QColor(0x1c, 0x18, 0x2a);
	c.tbarActive = QColor(0x29, 0x1f, 0x45);
	c.tbarAccentLeft = QColor(0xc4, 0xa3, 0xff);
	c.tbarAccentRight = QColor(0xf4, 0x72, 0xb6);
	c.translateButton = TranslateButtonStyle{
		.idleOpacity = 0.64,
		.hoverOpacity = 0.96,
		.gap = 10,
		.radius = 12,
		.bg = QColor(0x26, 0x20, 0x38, 224),
		.bgActive = QColor(0x4a, 0x32, 0x7d, 240),
		.border = QColor(0x7d, 0x68, 0xb5, 190),
		.borderActive = QColor(0xc4, 0xa3, 0xff, 245),
		.textColor = QColor(0xe8, 0xe0, 0xff),
		.textColorActive = QColor(0xff, 0xff, 0xff),
		.labelTranslate = u"\u7ffb\u8bd1"_q,
		.labelOriginal = u"\u539f\u6587"_q,
	};
	c.senderOrigin = SenderOriginStyle{
		.enabled = true,
		.headerOutsideBubble = true,
		.showDcFallback = true,
		.pillStyle = true,
		.fg = QColor(0xd4, 0xbc, 0xff),
		.bg = QColor(0x32, 0x25, 0x52, 224),
		.border = QColor(0x6c, 0x53, 0xa8, 184),
	};
	return c;
}

[[nodiscard]] QString ActiveThemePresetKey() {
	if (Window::Theme::IsNightMode()) {
		return u"kuromi-dark"_q;
	}
	if (const auto bg = Window::Theme::Background()) {
		const auto &path = bg->themeObject().pathAbsolute;
		if (path.contains(u"day-kuromi"_q, Qt::CaseInsensitive)
			|| path.contains(u"Kuromi-Light"_q, Qt::CaseInsensitive)) {
			return u"kuromi-light"_q;
		}
		if (path.contains(u"day-cumora"_q, Qt::CaseInsensitive)
			|| path.contains(u"Cumora"_q, Qt::CaseInsensitive)) {
			return u"cumora-light"_q;
		}
	}
	return u"cumora-light"_q;
}

[[nodiscard]] LiveUiConfig DefaultsForPreset(const QString &preset) {
	if (preset == u"kuromi-dark"_q) {
		return MakeKuromiDarkDefaults();
	}
	if (preset == u"kuromi-light"_q) {
		return MakeKuromiLightDefaults();
	}
	return MakeCumoraLightDefaults();
}

void ApplyJsonToConfig(const QJsonObject &root, LiveUiConfig &cfg) {
	if (const auto v = root.value(u"preset"_q); v.isString()) {
		cfg = DefaultsForPreset(v.toString().trimmed());
	}
	cfg.autoThemeSync = ParseBool(root, "autoThemeSync", cfg.autoThemeSync);
	cfg.enabled = ParseBool(root, "enabled", cfg.enabled);

	if (const auto v = root.value(u"dialogRow"_q); v.isObject()) {
		const auto o = v.toObject();
		cfg.cardRadius = ParseDouble(o, "cardRadius", cfg.cardRadius, 0., 22.);
		cfg.cardInsetX = ParseDouble(o, "cardInsetX", cfg.cardInsetX, 0., 18.);
		cfg.cardInsetY = ParseDouble(o, "cardInsetY", cfg.cardInsetY, 0., 10.);
		cfg.activeBgStart = ParseHex(o, "activeBgStart", cfg.activeBgStart);
		cfg.activeBgEnd = ParseHex(o, "activeBgEnd", cfg.activeBgEnd);
		const auto activeBorderAlpha = ParseDouble(o, "activeBorderAlpha", cfg.activeBorder.alphaF(), 0., 1.);
		cfg.activeBorder = ParseHex(o, "activeBorder", cfg.activeBorder, activeBorderAlpha);
		const auto hoverBgAlpha = ParseDouble(o, "hoverBgAlpha", cfg.hoverBg.alphaF(), 0., 1.);
		cfg.hoverBg = ParseHex(o, "hoverBg", cfg.hoverBg, hoverBgAlpha);
		const auto hoverBorderAlpha = ParseDouble(o, "hoverBorderAlpha", cfg.hoverBorder.alphaF(), 0., 1.);
		cfg.hoverBorder = ParseHex(o, "hoverBorder", cfg.hoverBorder, hoverBorderAlpha);
		cfg.showLeftBar = ParseBool(o, "showLeftBar", cfg.showLeftBar);
		cfg.leftBarTop = ParseHex(o, "leftBarTop", cfg.leftBarTop);
		cfg.leftBarBottom = ParseHex(o, "leftBarBottom", cfg.leftBarBottom);
	}

	if (const auto v = root.value(u"bubble"_q); v.isObject()) {
		const auto o = v.toObject();
		const auto inA = ParseDouble(o, "inBorderAlpha", cfg.inBorder.alphaF(), 0., 1.);
		const auto outA = ParseDouble(o, "outBorderAlpha", cfg.outBorder.alphaF(), 0., 1.);
		cfg.inBorder = ParseHex(o, "inBorder", cfg.inBorder, inA);
		cfg.outBorder = ParseHex(o, "outBorder", cfg.outBorder, outA);
		cfg.outSheenOpacity = ParseDouble(o, "outSheenOpacity", cfg.outSheenOpacity, 0., 1.);
		cfg.borderWidth = ParseDouble(o, "borderWidth", cfg.borderWidth, 0., 3.);
	}

	if (const auto v = root.value(u"composer"_q); v.isObject()) {
		const auto o = v.toObject();
		const auto bgA = ParseDouble(o, "cardBgAlpha", cfg.composerBg.alphaF(), 0., 1.);
		const auto idleA = ParseDouble(o, "idleBorderAlpha", cfg.composerIdleBorder.alphaF(), 0., 1.);
		cfg.composerBg = ParseHex(o, "cardBg", cfg.composerBg, bgA);
		cfg.composerIdleBorder = ParseHex(o, "idleBorder", cfg.composerIdleBorder, idleA);
		if (const auto m = o.value(u"glowMode"_q); m.isString()) {
			const auto mode = m.toString().trimmed();
			if (mode == u"conic-spin"_q) {
				cfg.glowMode = GlowMode::ConicSpin;
			} else if (mode == u"none"_q) {
				cfg.glowMode = GlowMode::None;
			} else {
				cfg.glowMode = GlowMode::SoftHalo;
			}
		}
		cfg.glowColor1 = ParseHex(o, "glowColor1", cfg.glowColor1);
		cfg.glowColor2 = ParseHex(o, "glowColor2", cfg.glowColor2);
		cfg.glowColor3 = ParseHex(o, "glowColor3", cfg.glowColor3);
		cfg.glowSpeed = ParseDouble(o, "glowSpeed", cfg.glowSpeed, 0.01, 0.4);
		cfg.composerRadius = ParseDouble(o, "radius", cfg.composerRadius, 4., 26.);
	}

	if (const auto v = root.value(u"topBar"_q); v.isObject()) {
		const auto o = v.toObject();
		cfg.topBarSheenOpacity = ParseDouble(o, "sheenOpacity", cfg.topBarSheenOpacity, 0., 1.);
		cfg.topBarHairline1 = ParseHex(o, "hairlineColor1", cfg.topBarHairline1);
		cfg.topBarHairline2 = ParseHex(o, "hairlineColor2", cfg.topBarHairline2);
		cfg.topBarHairlineOpacity = ParseDouble(o, "hairlineOpacity", cfg.topBarHairlineOpacity, 0., 1.);
	}

	if (const auto v = root.value(u"translateBar"_q); v.isObject()) {
		const auto o = v.toObject();
		cfg.tbarIdle = ParseHex(o, "bgIdle", cfg.tbarIdle);
		cfg.tbarActive = ParseHex(o, "bgActive", cfg.tbarActive);
		cfg.tbarAccentLeft = ParseHex(o, "accentLeft", cfg.tbarAccentLeft);
		cfg.tbarAccentRight = ParseHex(o, "accentRight", cfg.tbarAccentRight);
	}

	if (const auto v = root.value(u"translateButton"_q); v.isObject()) {
		const auto o = v.toObject();
		auto &b = cfg.translateButton;
		b.idleOpacity = ParseDouble(o, "idleOpacity", b.idleOpacity, 0.1, 1.);
		b.hoverOpacity = ParseDouble(o, "hoverOpacity", b.hoverOpacity, 0.2, 1.);
		b.gap = int(std::lround(ParseDouble(o, "gap", b.gap, 2., 32.)));
		b.radius = int(std::lround(ParseDouble(o, "radius", b.radius, 2., 20.)));
		const auto bgA = ParseDouble(o, "bgAlpha", b.bg.alphaF(), 0.1, 1.);
		const auto bgActA = ParseDouble(o, "bgActiveAlpha", b.bgActive.alphaF(), 0.1, 1.);
		b.bg = ParseHex(o, "bg", b.bg, bgA);
		b.bgActive = ParseHex(o, "bgActive", b.bgActive, bgActA);
		b.border = ParseHex(o, "border", b.border);
		b.borderActive = ParseHex(o, "borderActive", b.borderActive);
		b.textColor = ParseHex(o, "textColor", b.textColor);
		b.textColorActive = ParseHex(o, "textColorActive", b.textColorActive);
		if (const auto l = o.value(u"labelTranslate"_q); l.isString() && !l.toString().trimmed().isEmpty()) {
			b.labelTranslate = l.toString().trimmed();
		}
		if (const auto l = o.value(u"labelOriginal"_q); l.isString() && !l.toString().trimmed().isEmpty()) {
			b.labelOriginal = l.toString().trimmed();
		}
	}

	if (const auto v = root.value(u"senderOrigin"_q); v.isObject()) {
		const auto o = v.toObject();
		auto &s = cfg.senderOrigin;
		s.enabled = ParseBool(o, "enabled", s.enabled);
		s.headerOutsideBubble = ParseBool(o, "headerOutsideBubble", s.headerOutsideBubble);
		s.showDcFallback = ParseBool(o, "showDcFallback", s.showDcFallback);
		s.pillStyle = ParseBool(o, "pillStyle", s.pillStyle);
		s.fg = ParseHex(o, "fg", s.fg);
		const auto bgA = ParseDouble(o, "bgAlpha", s.bg.alphaF(), 0., 1.);
		const auto borderA = ParseDouble(o, "borderAlpha", s.border.alphaF(), 0., 1.);
		s.bg = ParseHex(o, "bg", s.bg, bgA);
		s.border = ParseHex(o, "border", s.border, borderA);
	}
}

void RepaintAllWindows() {
	if (!QApplication::instance()) {
		return;
	}
	for (QWidget *widget : QApplication::allWidgets()) {
		if (widget && widget->isVisible()) {
			widget->update();
		}
	}
}

class LiveConfigManager {
public:
	static LiveConfigManager &Instance() {
		static LiveConfigManager instance;
		return instance;
	}

	[[nodiscard]] const LiveUiConfig &config() {
		ensureInitialized();
		const auto themePreset = ActiveThemePresetKey();
		if (_hasDiskConfig) {
			if (_diskConfig.autoThemeSync && _diskConfig.preset != themePreset) {
				if (_themeFallbackPreset != themePreset) {
					_themeFallback = DefaultsForPreset(themePreset);
					_themeFallbackPreset = themePreset;
				}
				return _themeFallback;
			}
			return _diskConfig;
		}
		if (_themeFallbackPreset != themePreset) {
			_themeFallback = DefaultsForPreset(themePreset);
			_themeFallbackPreset = themePreset;
		}
		return _themeFallback;
	}

	void reloadNow() {
		ensureInitialized();
		loadFromDisk(true);
	}

private:
	void ensureInitialized() {
		if (_initialized) {
			return;
		}
		_initialized = true;
		loadFromDisk(false);
		setupWatcher();
	}

	void setupWatcher() {
		if (!QApplication::instance()) {
			return;
		}
		_watcher = std::make_unique<QFileSystemWatcher>();
		_debounce = std::make_unique<QTimer>();
		_debounce->setSingleShot(true);
		_debounce->setInterval(60);
		QObject::connect(_debounce.get(), &QTimer::timeout, [this] {
			rewatchPaths();
			loadFromDisk(true);
		});
		QObject::connect(
			_watcher.get(),
			&QFileSystemWatcher::fileChanged,
			[this](const QString &) {
				_debounce->start();
			});
		QObject::connect(
			_watcher.get(),
			&QFileSystemWatcher::directoryChanged,
			[this](const QString &) {
				_debounce->start();
			});
		rewatchPaths();
	}

	void rewatchPaths() {
		if (!_watcher) {
			return;
		}
		const auto path = ConfigPath();
		const auto dirPath = QFileInfo(path).absolutePath();
		if (QDir(dirPath).exists() && !_watcher->directories().contains(dirPath)) {
			_watcher->addPath(dirPath);
		}
		if (QFile::exists(path) && !_watcher->files().contains(path)) {
			_watcher->addPath(path);
		}
	}

	void loadFromDisk(bool repaint) {
		const auto path = ConfigPath();
		QFile file(path);
		if (!file.exists()) {
			_hasDiskConfig = false;
			if (repaint) {
				RepaintAllWindows();
			}
			return;
		}
		if (!file.open(QIODevice::ReadOnly)) {
			return;
		}
		QJsonParseError err{};
		const auto doc = QJsonDocument::fromJson(file.readAll(), &err);
		if (err.error != QJsonParseError::NoError || !doc.isObject()) {
			return;
		}
		auto next = MakeCumoraLightDefaults();
		ApplyJsonToConfig(doc.object(), next);
		_diskConfig = std::move(next);
		_hasDiskConfig = true;
		if (repaint) {
			RepaintAllWindows();
		}
	}

	bool _initialized = false;
	bool _hasDiskConfig = false;
	LiveUiConfig _diskConfig;
	QString _themeFallbackPreset;
	LiveUiConfig _themeFallback = MakeCumoraLightDefaults();
	std::unique_ptr<QFileSystemWatcher> _watcher;
	std::unique_ptr<QTimer> _debounce;
};

[[nodiscard]] QPainterPath VariableRoundedRectPath(
		const QRectF &r,
		qreal tl,
		qreal tr,
		qreal bl,
		qreal br) {
	const auto maxRx = r.width() * 0.5;
	const auto maxRy = r.height() * 0.5;
	const auto clampR = [&](qreal v) {
		return std::clamp(v, qreal(0.), std::min(maxRx, maxRy));
	};
	tl = clampR(tl);
	tr = clampR(tr);
	bl = clampR(bl);
	br = clampR(br);

	QPainterPath path;
	path.moveTo(r.left() + tl, r.top());
	path.lineTo(r.right() - tr, r.top());
	if (tr > 0.) {
		path.arcTo(
			QRectF(r.right() - 2. * tr, r.top(), 2. * tr, 2. * tr),
			90.,
			-90.);
	}
	path.lineTo(r.right(), r.bottom() - br);
	if (br > 0.) {
		path.arcTo(
			QRectF(r.right() - 2. * br, r.bottom() - 2. * br, 2. * br, 2. * br),
			0.,
			-90.);
	}
	path.lineTo(r.left() + bl, r.bottom());
	if (bl > 0.) {
		path.arcTo(
			QRectF(r.left(), r.bottom() - 2. * bl, 2. * bl, 2. * bl),
			270.,
			-90.);
	}
	path.lineTo(r.left(), r.top() + tl);
	if (tl > 0.) {
		path.arcTo(
			QRectF(r.left(), r.top(), 2. * tl, 2. * tl),
			180.,
			-90.);
	}
	path.closeSubpath();
	return path;
}

[[nodiscard]] QRectF DialogRowCardRect(
		QRect geometry,
		bool narrow,
		const LiveUiConfig &cfg) {
	const auto hInset = narrow
		? std::min(qreal(3.), cfg.cardInsetX)
		: cfg.cardInsetX;
	return QRectF(geometry).adjusted(
		hInset,
		cfg.cardInsetY,
		-hInset,
		-cfg.cardInsetY);
}

[[nodiscard]] QString CountryShortZh(const QString &isoUpper) {
	static const QHash<QString, QString> kNames = {
		{ u"CN"_q, QString::fromUtf8("\xe4\xb8\xad\xe5\x9b\xbd") },
		{ u"HK"_q, QString::fromUtf8("\xe9\xa6\x99\xe6\xb8\xaf") },
		{ u"MO"_q, QString::fromUtf8("\xe6\xbe\xb3\xe9\x97\xa8") },
		{ u"TW"_q, QString::fromUtf8("\xe5\x8f\xb0\xe6\xb9\xbe") },
		{ u"US"_q, QString::fromUtf8("\xe7\xbe\x8e\xe5\x9b\xbd") },
		{ u"CA"_q, QString::fromUtf8("\xe5\x8a\xa0\xe6\x8b\xbf\xe5\xa4\xa7") },
		{ u"GB"_q, QString::fromUtf8("\xe8\x8b\xb1\xe5\x9b\xbd") },
		{ u"VN"_q, QString::fromUtf8("\xe8\xb6\x8a\xe5\x8d\x97") },
		{ u"SG"_q, QString::fromUtf8("\xe6\x96\xb0\xe5\x8a\xa0\xe5\x9d\xa1") },
		{ u"MY"_q, QString::fromUtf8("\xe9\xa9\xac\xe6\x9d\xa5\xe8\xa5\xbf\xe4\xba\x9a") },
		{ u"JP"_q, QString::fromUtf8("\xe6\x97\xa5\xe6\x9c\xac") },
		{ u"KR"_q, QString::fromUtf8("\xe9\x9f\xa9\xe5\x9b\xbd") },
		{ u"TH"_q, QString::fromUtf8("\xe6\xb3\xb0\xe5\x9b\xbd") },
		{ u"ID"_q, QString::fromUtf8("\xe5\x8d\xb0\xe5\xb0\xbc") },
		{ u"PH"_q, QString::fromUtf8("\xe8\x8f\xb2\xe5\xbe\x8b\xe5\xae\xbe") },
		{ u"IN"_q, QString::fromUtf8("\xe5\x8d\xb0\xe5\xba\xa6") },
		{ u"AU"_q, QString::fromUtf8("\xe6\xbe\xb3\xe6\xb4\xb2") },
		{ u"NZ"_q, QString::fromUtf8("\xe6\x96\xb0\xe8\xa5\xbf\xe5\x85\xb0") },
		{ u"RU"_q, QString::fromUtf8("\xe4\xbf\x84\xe7\xbd\x97\xe6\x96\xaf") },
		{ u"UA"_q, QString::fromUtf8("\xe4\xb9\x8c\xe5\x85\x8b\xe5\x85\xb0") },
		{ u"BY"_q, QString::fromUtf8("\xe7\x99\xbd\xe4\xbf\x84") },
		{ u"KZ"_q, QString::fromUtf8("\xe5\x93\x88\xe8\x90\xa8\xe5\x85\x8b") },
		{ u"DE"_q, QString::fromUtf8("\xe5\xbe\xb7\xe5\x9b\xbd") },
		{ u"FR"_q, QString::fromUtf8("\xe6\xb3\x95\xe5\x9b\xbd") },
		{ u"IT"_q, QString::fromUtf8("\xe6\x84\x8f\xe5\xa4\xa7\xe5\x88\xa9") },
		{ u"ES"_q, QString::fromUtf8("\xe8\xa5\xbf\xe7\x8f\xad\xe7\x89\x99") },
		{ u"NL"_q, QString::fromUtf8("\xe8\x8d\xb7\xe5\x85\xb0") },
		{ u"PL"_q, QString::fromUtf8("\xe6\xb3\xa2\xe5\x85\xb0") },
		{ u"SE"_q, QString::fromUtf8("\xe7\x91\x9e\xe5\x85\xb8") },
		{ u"CH"_q, QString::fromUtf8("\xe7\x91\x9e\xe5\xa3\xab") },
		{ u"AT"_q, QString::fromUtf8("\xe5\xa5\xa5\xe5\x9c\xb0\xe5\x88\xa9") },
		{ u"BE"_q, QString::fromUtf8("\xe6\xaf\x94\xe5\x88\xa9\xe6\x97\xb6") },
		{ u"PT"_q, QString::fromUtf8("\xe8\x91\xa1\xe8\x90\x84\xe7\x89\x99") },
		{ u"CZ"_q, QString::fromUtf8("\xe6\x8d\xb7\xe5\x85\x8b") },
		{ u"TR"_q, QString::fromUtf8("\xe5\x9c\x9f\xe8\x80\xb3\xe5\x85\xb6") },
		{ u"AE"_q, QString::fromUtf8("\xe9\x98\xbf\xe8\x81\x94\xe9\x85\x8b") },
		{ u"SA"_q, QString::fromUtf8("\xe6\xb2\x99\xe7\x89\xb9") },
		{ u"IL"_q, QString::fromUtf8("\xe4\xbb\xa5\xe8\x89\xb2\xe5\x88\x97") },
		{ u"BR"_q, QString::fromUtf8("\xe5\xb7\xb4\xe8\xa5\xbf") },
		{ u"MX"_q, QString::fromUtf8("\xe5\xa2\xa8\xe8\xa5\xbf\xe5\x93\xa5") },
		{ u"AR"_q, QString::fromUtf8("\xe9\x98\xbf\xe6\xa0\xb9\xe5\xbb\xb7") },
		{ u"CO"_q, QString::fromUtf8("\xe5\x93\xa5\xe4\xbc\xa6\xe6\xaf\x94\xe4\xba\x9a") },
		{ u"CL"_q, QString::fromUtf8("\xe6\x99\xba\xe5\x88\xa9") },
		{ u"NG"_q, QString::fromUtf8("\xe5\xb0\xbc\xe6\x97\xa5\xe5\x88\xa9\xe4\xba\x9a") },
		{ u"ZA"_q, QString::fromUtf8("\xe5\x8d\x97\xe9\x9d\x9e") },
		{ u"EG"_q, QString::fromUtf8("\xe5\x9f\x83\xe5\x8f\x8a") },
		{ u"PK"_q, QString::fromUtf8("\xe5\xb7\xb4\xe5\x9f\xba\xe6\x96\xaf\xe5\x9d\xa6") },
		{ u"BD"_q, QString::fromUtf8("\xe5\xad\x9f\xe5\x8a\xa0\xe6\x8b\x89") },
		{ u"MM"_q, QString::fromUtf8("\xe7\xbc\x85\xe7\x94\xb8") },
		{ u"KH"_q, QString::fromUtf8("\xe6\x9f\xac\xe5\x9f\x94\xe5\xaf\xa8") },
		{ u"LA"_q, QString::fromUtf8("\xe8\x80\x81\xe6\x8c\x9d") },
		{ u"IR"_q, QString::fromUtf8("\xe4\xbc\x8a\xe6\x9c\x97") },
		{ u"UZ"_q, QString::fromUtf8("\xe4\xb9\x8c\xe5\x85\xb9\xe5\x88\xab\xe5\x85\x8b") },
		{ u"FT"_q, QString::fromUtf8("\xe5\x8c\xbf\xe5\x90\x8d\xe5\x8f\xb7") },
	};
	if (const auto it = kNames.constFind(isoUpper); it != kNames.cend()) {
		return *it;
	}
	return Countries::Instance().countryNameByISO2(isoUpper);
}

[[nodiscard]] QString FormatCountryLabel(const QString &isoRaw) {
	const auto iso = isoRaw.trimmed().toUpper();
	if (iso.isEmpty()) {
		return QString();
	}
	const auto name = CountryShortZh(iso);
	if (name.isEmpty()) {
		return iso;
	}
	return iso + QString::fromUtf8(" \xc2\xb7 ") + name;
}

[[nodiscard]] QString ResolvePeerDcRegion(not_null<PeerData*> peer) {
	int32 dcId = int32(peer->owner().statsDcId(peer));
	if (dcId <= 0) {
		const auto loc = peer->userpicLocation();
		if (const auto storage = std::get_if<StorageFileLocation>(&loc.file().data)) {
			dcId = storage->dcId();
		}
	}
	switch (dcId) {
	case 1: return QString::fromUtf8("DC1 \xc2\xb7 \xe7\xbe\x8e\xe6\xb4\xb2");
	case 2: return QString::fromUtf8("DC2 \xc2\xb7 \xe6\xac\xa7\xe6\xb4\xb2");
	case 3: return QString::fromUtf8("DC3 \xc2\xb7 \xe7\xbe\x8e\xe6\xb4\xb2");
	case 4: return QString::fromUtf8("DC4 \xc2\xb7 \xe6\xac\xa7\xe6\xb4\xb2");
	case 5: return QString::fromUtf8("DC5 \xc2\xb7 \xe4\xba\x9a\xe5\xa4\xaa");
	default: return QString();
	}
}

class OriginFetchScheduler {
public:
	static OriginFetchScheduler &Instance() {
		static OriginFetchScheduler instance;
		return instance;
	}

	void enqueue(not_null<UserData*> user) {
		if (!QApplication::instance()) {
			return;
		}
		const auto rawId = user->id.value;
		if (_requested.size() > 2048) {
			_requested.clear();
		}
		if (!_requested.emplace(rawId).second) {
			return;
		}
		if (_queue.size() >= 32) {
			_queue.pop_front();
		}
		_queue.push_back(Entry{
			.session = base::make_weak(&user->session()),
			.peerId = user->id,
		});
		ensureTimers();
		if (_fetchTimer && !_fetchTimer->isActive()) {
			_fetchTimer->start();
		}
	}

private:
	struct Entry {
		base::weak_ptr<Main::Session> session;
		PeerId peerId;
	};

	struct WatchEntry {
		base::weak_ptr<Main::Session> session;
		PeerId peerId;
		int checksLeft = 8;
	};

	void ensureTimers() {
		if (!_fetchTimer) {
			_fetchTimer = std::make_unique<QTimer>();
			_fetchTimer->setInterval(1200);
			QObject::connect(_fetchTimer.get(), &QTimer::timeout, [this] {
				tickFetch();
			});
		}
		if (!_watchTimer) {
			_watchTimer = std::make_unique<QTimer>();
			_watchTimer->setInterval(500);
			QObject::connect(_watchTimer.get(), &QTimer::timeout, [this] {
				tickWatch();
			});
		}
	}

	void tickFetch() {
		while (!_queue.empty()) {
			auto entry = std::move(_queue.front());
			_queue.pop_front();
			const auto session = entry.session.get();
			if (!session) {
				continue;
			}
			const auto peer = session->data().peerLoaded(entry.peerId);
			if (!peer || peer->barSettings().has_value()) {
				continue;
			}
			session->api().requestPeerSettings(peer);
			if (_watching.size() < 24) {
				_watching.push_back(WatchEntry{
					.session = entry.session,
					.peerId = entry.peerId,
					.checksLeft = 10,
				});
				if (_watchTimer && !_watchTimer->isActive()) {
					_watchTimer->start();
				}
			}
			return;
		}
		if (_fetchTimer) {
			_fetchTimer->stop();
		}
	}

	void tickWatch() {
		auto anyArrived = false;
		for (auto it = _watching.begin(); it != _watching.end();) {
			const auto session = it->session.get();
			if (!session) {
				it = _watching.erase(it);
				continue;
			}
			const auto peer = session->data().peerLoaded(it->peerId);
			if (!peer) {
				it = _watching.erase(it);
				continue;
			}
			if (peer->barSettings().has_value()) {
				if (!peer->phoneCountryCode().isEmpty()) {
					anyArrived = true;
				}
				it = _watching.erase(it);
				continue;
			}
			if (--it->checksLeft <= 0) {
				it = _watching.erase(it);
			} else {
				++it;
			}
		}
		if (anyArrived) {
			RepaintAllWindows();
		}
		if (_watching.empty() && _watchTimer) {
			_watchTimer->stop();
		}
	}

	std::unordered_set<uint64> _requested;
	std::deque<Entry> _queue;
	std::vector<WatchEntry> _watching;
	std::unique_ptr<QTimer> _fetchTimer;
	std::unique_ptr<QTimer> _watchTimer;
};

} // namespace

QString ConfigPath() {
	return cWorkingDir() + u"tdata/kuromi_ui.json"_q;
}

void ReloadConfigNow() {
	LiveConfigManager::Instance().reloadNow();
}

bool IsEnabled() {
	if (!AyuSettings::getInstance().kuromiUiEffects()) {
		return false;
	}
	return LiveConfigManager::Instance().config().enabled;
}

bool IsDark() {
	return Window::Theme::IsNightMode();
}

TranslateButtonStyle CurrentTranslateButtonStyle() {
	return LiveConfigManager::Instance().config().translateButton;
}

int TranslateButtonGap() {
	return LiveConfigManager::Instance().config().translateButton.gap;
}

SenderOriginStyle CurrentSenderOriginStyle() {
	return LiveConfigManager::Instance().config().senderOrigin;
}

int SenderHeaderOutsideGap() {
	const auto &cfg = LiveConfigManager::Instance().config();
	return (cfg.enabled && cfg.senderOrigin.headerOutsideBubble) ? 6 : 0;
}

QString SenderOriginLabel(PeerData *peer) {
	if (!peer) {
		return QString();
	}
	const auto &cfg = LiveConfigManager::Instance().config();
	if (!cfg.senderOrigin.enabled) {
		return QString();
	}
	const auto user = peer->asUser();
	if (!user
		|| user->isBot()
		|| user->isSupport()
		|| user->isServiceUser()
		|| user->isNotificationsUser()) {
		return QString();
	}

	// Tier 1: Telegram PeerSettings phone_country ISO2.
	if (const auto iso = user->phoneCountryCode(); !iso.isEmpty()) {
		return FormatCountryLabel(iso);
	}

	// Tier 2: Visible phone number -> ISO2 country lookup (zero network).
	if (auto phone = user->phone(); !phone.isEmpty()) {
		if (phone.startsWith(QLatin1Char('+'))) {
			phone.remove(0, 1);
		}
		if (const auto iso = Countries::Instance().countryISO2ByPhone(phone);
			!iso.isEmpty()) {
			return FormatCountryLabel(iso);
		}
	}

	// Schedule throttled PeerSettings fetch for non-self users without cached settings.
	if (!user->isSelf() && !user->barSettings().has_value()) {
		OriginFetchScheduler::Instance().enqueue(user);
	}

	// Tier 3: Optional DC region fallback.
	if (cfg.senderOrigin.showDcFallback) {
		return ResolvePeerDcRegion(user);
	}
	return QString();
}

int SenderOriginWidth(const QString &label) {
	if (label.isEmpty()) {
		return 0;
	}
	const auto &style = LiveConfigManager::Instance().config().senderOrigin;
	const auto textWidth = st::msgDateTextStyle.font->width(label);
	return style.pillStyle ? (textWidth + 12) : textWidth;
}

void PaintSenderOrigin(
		QPainter &p,
		int x,
		int y,
		int availableWidth,
		int rowHeight,
		const QString &label) {
	if (label.isEmpty() || availableWidth <= 12 || rowHeight <= 0) {
		return;
	}
	const auto &style = LiveConfigManager::Instance().config().senderOrigin;
	const auto font = st::msgDateTextStyle.font;
	const auto fullWidth = SenderOriginWidth(label);
	const auto drawWidth = std::min(fullWidth, availableWidth);
	if (drawWidth <= 12) {
		return;
	}

	p.save();
	PainterHighQualityEnabler hq(p);
	p.setFont(font);

	if (style.pillStyle) {
		const auto pillHeight = std::min(rowHeight, font->height + 3);
		const auto pillTop = y + (rowHeight - pillHeight) / 2;
		const auto pillRect = QRectF(x, pillTop, drawWidth, pillHeight);
		const auto radius = std::min(qreal(5.), pillHeight * 0.5);
		const auto textMaxW = std::max(0, drawWidth - 12);
		const auto drawnText = (fullWidth > availableWidth)
			? font->elided(label, textMaxW)
			: label;

		p.setBrush(style.bg);
		if (style.border.alpha() > 0) {
			p.setPen(QPen(style.border, 1.));
			p.drawRoundedRect(
				pillRect.adjusted(0.5, 0.5, -0.5, -0.5),
				std::max(qreal(0.), radius - 0.5),
				std::max(qreal(0.), radius - 0.5));
		} else {
			p.setPen(Qt::NoPen);
			p.drawRoundedRect(pillRect, radius, radius);
		}
		p.setPen(style.fg);
		p.drawText(
			QRect(x + 6, pillTop, textMaxW, pillHeight),
			Qt::AlignCenter,
			drawnText);
	} else {
		const auto drawnText = (fullWidth > availableWidth)
			? font->elided(label, drawWidth)
			: label;
		p.setPen(style.fg);
		p.drawText(
			QRect(x, y, drawWidth, rowHeight),
			Qt::AlignVCenter | Qt::AlignLeft,
			drawnText);
	}

	p.restore();
}

QPainterPath DialogRowCardPath(QRect geometry, bool narrow) {
	const auto &cfg = LiveConfigManager::Instance().config();
	QPainterPath path;
	const auto card = DialogRowCardRect(geometry, narrow, cfg);
	if (card.width() > 4. && card.height() > 4.) {
		path.addRoundedRect(card, cfg.cardRadius, cfg.cardRadius);
	}
	return path;
}

void PaintDialogRowCard(
		QPainter &p,
		QRect geometry,
		bool active,
		bool selected,
		bool narrow) {
	if (!active && !selected) {
		return;
	}
	const auto &cfg = LiveConfigManager::Instance().config();
	const auto card = DialogRowCardRect(geometry, narrow, cfg);
	if (card.width() <= 6. || card.height() <= 6.) {
		return;
	}

	p.save();
	PainterHighQualityEnabler hq(p);

	const auto r = cfg.cardRadius;
	if (active) {
		QLinearGradient fillGrad(card.topLeft(), card.bottomRight());
		fillGrad.setColorAt(0.0, cfg.activeBgStart);
		fillGrad.setColorAt(1.0, cfg.activeBgEnd);
		p.setPen(Qt::NoPen);
		p.setBrush(fillGrad);
		p.drawRoundedRect(card, r, r);

		if (cfg.activeBorder.alpha() > 0) {
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(cfg.activeBorder, 1.));
			p.drawRoundedRect(
				card.adjusted(0.5, 0.5, -0.5, -0.5),
				std::max(qreal(0.), r - 0.5),
				std::max(qreal(0.), r - 0.5));
		}

		if (cfg.showLeftBar) {
			const auto barInsetV = std::min(qreal(10.), card.height() * 0.22);
			const auto barRect = QRectF(
				card.left() + 2.,
				card.top() + barInsetV,
				3.5,
				std::max(qreal(8.), card.height() - barInsetV * 2.));
			QLinearGradient barGrad(barRect.topLeft(), barRect.bottomLeft());
			barGrad.setColorAt(0.0, cfg.leftBarTop);
			barGrad.setColorAt(1.0, cfg.leftBarBottom);
			p.setPen(Qt::NoPen);
			p.setBrush(barGrad);
			p.drawRoundedRect(barRect, 1.75, 1.75);
		}
	} else {
		p.setBrush(cfg.hoverBg);
		p.setPen(cfg.hoverBorder.alpha() > 0
			? QPen(cfg.hoverBorder, 1.)
			: QPen(Qt::NoPen));
		p.drawRoundedRect(
			card.adjusted(0.5, 0.5, -0.5, -0.5),
			std::max(qreal(0.), r - 0.5),
			std::max(qreal(0.), r - 0.5));
	}

	p.restore();
}

void PaintComposerGlow(
		QPainter &p,
		QRect full,
		bool roundedMode,
		int radius,
		bool focused,
		crl::time elapsedMs) {
	if (full.width() <= 24 || full.height() <= 16) {
		return;
	}
	const auto &cfg = LiveConfigManager::Instance().config();
	const auto frame = roundedMode
		? QRectF(full).adjusted(1.5, 1.5, -1.5, -1.5)
		: QRectF(full).adjusted(5., 3.5, -5., -3.5);
	const auto r = roundedMode
		? qreal(std::max(radius - 1, 6))
		: std::min(cfg.composerRadius, frame.height() * 0.45);

	p.save();
	PainterHighQualityEnabler hq(p);

	if (!roundedMode) {
		p.setPen(Qt::NoPen);
		p.setBrush(cfg.composerBg);
		p.drawRoundedRect(frame, r, r);
	}

	if (!focused || cfg.glowMode == GlowMode::None) {
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(cfg.composerIdleBorder, 1.));
		p.drawRoundedRect(frame, r, r);
		p.restore();
		return;
	}

	if (cfg.glowMode == GlowMode::SoftHalo) {
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(WithAlpha(cfg.glowColor2, 0.48), 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p.drawRoundedRect(frame, r, r);
		p.setPen(QPen(WithAlpha(cfg.glowColor1, 0.92), 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p.drawRoundedRect(frame, r, r);
		p.restore();
		return;
	}

	const auto angle = std::fmod(double(elapsedMs) * cfg.glowSpeed, 360.0);
	QConicalGradient glowGrad(frame.center(), -angle);
	QConicalGradient haloGrad(frame.center(), -angle);
	glowGrad.setColorAt(0.00, WithAlpha(cfg.glowColor1, 0.92));
	glowGrad.setColorAt(0.32, WithAlpha(cfg.glowColor2, 0.95));
	glowGrad.setColorAt(0.62, WithAlpha(cfg.glowColor3, 0.92));
	glowGrad.setColorAt(1.00, WithAlpha(cfg.glowColor1, 0.92));

	haloGrad.setColorAt(0.00, WithAlpha(cfg.glowColor1, 0.22));
	haloGrad.setColorAt(0.32, WithAlpha(cfg.glowColor2, 0.28));
	haloGrad.setColorAt(0.62, WithAlpha(cfg.glowColor3, 0.24));
	haloGrad.setColorAt(1.00, WithAlpha(cfg.glowColor1, 0.22));

	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QBrush(haloGrad), 4.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.drawRoundedRect(frame, r, r);

	p.setPen(QPen(QBrush(glowGrad), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.drawRoundedRect(frame, r, r);

	p.restore();
}

void PaintMessageBubbleOverlay(
		QPainter &p,
		QRect geometry,
		int radiusTopLeft,
		int radiusTopRight,
		int radiusBottomLeft,
		int radiusBottomRight,
		bool outbg,
		bool isPattern,
		bool isPartialSlice) {
	if (isPartialSlice || geometry.width() <= 8 || geometry.height() <= 8) {
		return;
	}
	const auto &cfg = LiveConfigManager::Instance().config();
	const auto dark = IsDark();
	const auto rect = QRectF(geometry);

	p.save();
	PainterHighQualityEnabler hq(p);

	if (outbg && !isPattern && cfg.outSheenOpacity > 0.005) {
		const auto fillPath = VariableRoundedRectPath(
			rect,
			radiusTopLeft,
			radiusTopRight,
			radiusBottomLeft,
			radiusBottomRight);
		QLinearGradient sheen(rect.topLeft(), rect.bottomRight());
		const auto k = cfg.outSheenOpacity;
		if (dark) {
			sheen.setColorAt(0.0, QColor(0x9b, 0x73, 0xf5, int(120 * k)));
			sheen.setColorAt(0.52, QColor(0x73, 0x56, 0xba, int(24 * k)));
			sheen.setColorAt(1.0, QColor(0x1b, 0x11, 0x33, int(140 * k)));
		} else {
			sheen.setColorAt(0.0, QColor(0xff, 0xff, 0xff, int(200 * k)));
			sheen.setColorAt(0.50, QColor(0xec, 0xe5, 0xf9, 0));
			sheen.setColorAt(1.0, QColor(0x7c, 0x4d, 0xdb, int(90 * k)));
		}
		p.setPen(Qt::NoPen);
		p.setBrush(sheen);
		p.drawPath(fillPath);
	}

	if (cfg.borderWidth > 0.05) {
		const auto borderColor = outbg ? cfg.outBorder : cfg.inBorder;
		if (borderColor.alpha() > 0) {
			const auto edgePath = VariableRoundedRectPath(
				rect.adjusted(0.5, 0.5, -0.5, -0.5),
				std::max(0, radiusTopLeft - 1),
				std::max(0, radiusTopRight - 1),
				std::max(0, radiusBottomLeft - 1),
				std::max(0, radiusBottomRight - 1));
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(borderColor, cfg.borderWidth));
			p.drawPath(edgePath);
		}
	}

	p.restore();
}

void PaintTranslateBarBackground(
		QPainter &p,
		QRect rect,
		bool active) {
	if (rect.width() <= 0 || rect.height() <= 0) {
		return;
	}
	const auto &cfg = LiveConfigManager::Instance().config();
	const auto r = QRectF(rect);
	p.save();
	PainterHighQualityEnabler hq(p);

	p.fillRect(rect, active ? cfg.tbarActive : cfg.tbarIdle);

	if (active) {
		QLinearGradient topGlow(r.topLeft(), r.topRight());
		topGlow.setColorAt(0.0, WithAlpha(cfg.tbarAccentLeft, 0.25));
		topGlow.setColorAt(0.35, WithAlpha(cfg.tbarAccentLeft, 0.8));
		topGlow.setColorAt(0.65, WithAlpha(cfg.tbarAccentRight, 0.8));
		topGlow.setColorAt(1.0, WithAlpha(cfg.tbarAccentRight, 0.25));
		p.setPen(Qt::NoPen);
		p.setBrush(topGlow);
		p.drawRect(QRectF(r.left(), r.top(), r.width(), 1.5));
	}

	p.setPen(Qt::NoPen);
	p.setBrush(WithAlpha(cfg.topBarHairline1, cfg.topBarHairlineOpacity));
	p.drawRect(QRectF(r.left(), r.bottom() - 1.0, r.width(), 1.0));

	p.restore();
}

void PaintTopBarAccent(
		QPainter &p,
		QRect rect) {
	if (rect.width() <= 8 || rect.height() <= 4) {
		return;
	}
	const auto &cfg = LiveConfigManager::Instance().config();
	const auto dark = IsDark();
	const auto r = QRectF(rect);
	p.save();
	PainterHighQualityEnabler hq(p);

	if (cfg.topBarSheenOpacity > 0.005) {
		QLinearGradient sheen(r.topLeft(), QPointF(r.left(), r.top() + r.height() * 0.58));
		const auto tint = dark ? QColor(0xc4, 0xa3, 0xff) : QColor(0xff, 0xff, 0xff);
		sheen.setColorAt(0.0, WithAlpha(tint, cfg.topBarSheenOpacity));
		sheen.setColorAt(1.0, WithAlpha(tint, 0.));
		p.setPen(Qt::NoPen);
		p.setBrush(sheen);
		p.drawRect(QRectF(r.left(), r.top(), r.width(), r.height() * 0.58));
	}

	if (cfg.topBarHairlineOpacity > 0.005) {
		QLinearGradient hairline(r.bottomLeft(), r.bottomRight());
		hairline.setColorAt(0.0, WithAlpha(cfg.topBarHairline1, cfg.topBarHairlineOpacity));
		hairline.setColorAt(1.0, WithAlpha(cfg.topBarHairline2, cfg.topBarHairlineOpacity));
		p.setPen(Qt::NoPen);
		p.setBrush(hairline);
		p.drawRect(QRectF(r.left(), r.bottom() - 1.0, r.width(), 1.0));
	}

	p.restore();
}

} // namespace AyuUi::KuromiFx

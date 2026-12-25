/* SPDX-License-Identifier: Apache-2.0 */
/* The tokens remembered: see token_vault.h. */
#include "io/token_vault.h"

#include <QCryptographicHash>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#elif defined(Q_OS_ANDROID)
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace {

TokenVault *testVault = nullptr;
bool testNone = false;

#ifdef Q_OS_WIN

class WindowsVault : public TokenVault {
public:
	bool put(const QString &place, const QString &token) override {
		QByteArray plain = token.toUtf8(), salt = saltOf(place);
		DATA_BLOB in = blob(plain), entropy = blob(salt), out{};
		const bool ok = CryptProtectData(&in, L"EVRe Studio", &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
		SecureZeroMemory(plain.data(), size_t(plain.size()));
		if (!ok) return false;
		const QByteArray sealed(reinterpret_cast<const char *>(out.pbData), qsizetype(out.cbData));
		LocalFree(out.pbData);
		QSettings settings;
		settings.setValue(keyOf(place), QString::fromLatin1(sealed.toBase64()));
		settings.sync();
		return settings.status() == QSettings::NoError;
	}
	QString get(const QString &place) override {
		QByteArray sealed = QByteArray::fromBase64(QSettings().value(keyOf(place)).toString().toLatin1()), salt = saltOf(place);
		if (sealed.isEmpty()) return {};
		DATA_BLOB in = blob(sealed), entropy = blob(salt), out{};
		if (!CryptUnprotectData(&in, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return {};
		const QString token = QString::fromUtf8(reinterpret_cast<const char *>(out.pbData), qsizetype(out.cbData));
		SecureZeroMemory(out.pbData, out.cbData);
		LocalFree(out.pbData);
		return token;
	}
	bool has(const QString &place) override { return QSettings().contains(keyOf(place)); }
	void drop(const QString &place) override { QSettings().remove(keyOf(place)); }

private:
	static DATA_BLOB blob(QByteArray &bytes) { return { DWORD(bytes.size()), reinterpret_cast<BYTE *>(bytes.data()) }; }
	static QByteArray saltOf(const QString &place) { return QByteArrayLiteral("EVRe Studio token\n") + place.toUtf8(); }
	static QString keyOf(const QString &place) {
		return QStringLiteral("tokens/") + QString::fromLatin1(QCryptographicHash::hash(place.toUtf8(), QCryptographicHash::Sha256).toHex());
	}
};

#elif defined(Q_OS_ANDROID)

const char *const JAVA = "com/teknile/evre/EvreTokens";

class AndroidVault : public TokenVault {
public:
	bool put(const QString &place, const QString &token) override {
		return QJniObject::callStaticMethod<jboolean>(JAVA, "put", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)Z",
				context().object(), text(place).object<jstring>(), text(token).object<jstring>());
	}
	QString get(const QString &place) override {
		return QJniObject::callStaticObjectMethod(JAVA, "get", "(Landroid/content/Context;Ljava/lang/String;)Ljava/lang/String;",
				context().object(), text(place).object<jstring>()).toString();
	}
	bool has(const QString &place) override {
		return QJniObject::callStaticMethod<jboolean>(JAVA, "has", "(Landroid/content/Context;Ljava/lang/String;)Z", context().object(),
				text(place).object<jstring>());
	}
	void drop(const QString &place) override {
		QJniObject::callStaticMethod<void>(JAVA, "drop", "(Landroid/content/Context;Ljava/lang/String;)V", context().object(),
				text(place).object<jstring>());
	}

private:
	static QJniObject context() { return QNativeInterface::QAndroidApplication::context(); }
	static QJniObject text(const QString &value) { return QJniObject::fromString(value); }
};

#endif

} // namespace

QString TokenVault::place(const QString &host, int port) {
	return host.trimmed().toLower() + QLatin1Char(':') + QString::number(port);
}

TokenVault *TokenVault::system() {
#ifdef Q_OS_WIN
	static WindowsVault vault;
	return &vault;
#elif defined(Q_OS_ANDROID)
	static AndroidVault vault;
	return &vault;
#else
	return nullptr;
#endif
}

TokenVault *TokenVault::current() { return testNone ? nullptr : testVault ? testVault : system(); }

void TokenVault::setForTests(TokenVault *vault, bool none) {
	testVault = vault;
	testNone = none;
}

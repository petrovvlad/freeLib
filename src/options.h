#ifndef OPTIONS_H
#define OPTIONS_H

#include <QApplication>
#include <QString>
#include <QStandardPaths>
#include <QSettings>
#include <QFlags>
#include <qnamespace.h>

#include <set>

#include "utilites.h"


enum SendType{ST_Device, ST_Mail};

struct ToolsOptions
{
    QString sPath; //приложение
    QString sArgs; //параметры
};

struct FontExportOptions
{
    QString sFont;
    QString sFontB;
    QString sFontI;
    QString sFontBI;
    int nFontSize;
    bool bUse;
    quint8 nTag;
};

enum class BookFormat : quint32{
    asis   = 0x01 << 0,
    fb2    = 0x01 << 1,
    epub2  = 0x01 << 2,
    epub3  = 0x01 << 3,
    kepub  = 0x01 << 4,
    kepub3 = 0x01 << 5,
    azw3   = 0x01 << 6,
    azw8   = 0x01 << 7,
    kfx    = 0x01 << 8,
    mobi   = 0x01 << 9,
    mobi7  = 0x01 << 10,
    pdf    = 0x01 << 11,
    txt    = 0x01 << 12,
    md     = 0x01 << 13,
    other  = 0x01 << 30
    //,djvu   = 0x01 << 14
};

Q_DECLARE_FLAGS(BookFormats, BookFormat);
Q_DECLARE_OPERATORS_FOR_FLAGS(BookFormats);
Q_DECLARE_METATYPE(BookFormat)

enum class Converter : quint32{
    none      = 0x01 << 0,
    freeLib   = 0x01 << 1,
    kindlegen = 0x01 << 2,
    fbc       = 0x01 << 3
};

Q_DECLARE_FLAGS(Converters, Converter);
Q_DECLARE_OPERATORS_FOR_FLAGS(Converters);
Q_DECLARE_METATYPE(Converter)

namespace g {
    using enum Converter;
    using enum BookFormat;

    inline std::set<std::tuple<Converter, BookFormats, BookFormats>> conversions =
    {{none,      BookFormats(~0U), asis},
     {freeLib,   fb2,              epub2},
     {kindlegen, fb2|epub2,        azw3|mobi|mobi7},
     {fbc,       fb2,              epub2|epub3|azw3|pdf}};

    inline std::map<QString, BookFormat> inputFormats =
        {{u"fb2"_s,  fb2},
         {u"epub"_s, epub2},
         {u""_s,     other}};

    inline std::map<Converter, bool> converterInstalled =
        {{none, true}, {freeLib, true}};

    inline const std::map<BookFormat, QString> stringFormat =
        {{asis,   u"-"_s},
         {fb2,    u"fb2"_s},
         {epub2,  u"epub2"_s},
         {epub3,  u"epub3"_s},
         {kepub,  u"kepub"_s},
         {kepub3, u"kepub3"_s},
         {azw3,   u"azw3"_s},
         {azw8,   u"azw8"_s},
         {kfx,    u"kfx"_s},
         {mobi,   u"mobi"_s},
         {mobi7,  u"mobi7"_s},
         {pdf,    u"pdf"_s},
         {txt,    u"txt"_s},
         {md,     u"md"_s}};

    inline const std::map<BookFormat, QString> stringExt =
        {{fb2,    u"fb2"_s},
         {epub2,  u"epub"_s},
         {epub3,  u"epub"_s},
         {kepub,  u"kepub"_s},
         {kepub3, u"kepub"_s},
         {azw3,   u"azw"_s},
         {azw8,   u"azw"_s},
         {kfx,    u"kfx"_s},
         {mobi,   u"mobi"_s},
         {mobi7,  u"mobi"_s},
         {pdf,    u"pdf"_s},
         {txt,    u"txt"_s},
         {md,     u"md"_s}};


    inline std::map<Converter, QString> stringConverter =
        {{none,      u""_s},
         {freeLib,   u"freeLib"_s},
         {kindlegen, u"kindlegen"_s},
         {fbc,       u"fbc"_s}};
}

struct ExportOptions
{
    ExportOptions();
    ExportOptions(const QString &_sName, BookFormat _OtputFormat, Converter _converter, bool _bDefault);
    void Save(QSharedPointer<QSettings> pSettings, bool bSavePasswords = true);
    void Load(QSharedPointer<QSettings> pSettings);

    inline static const QString sDefaultEexpFileName = u"%a/[[%s/][%n2] ]%b"_s;
    inline static const QString sDefaultDropcapsFont = u"sangha.ttf"_s;
    inline static const QString sDefaultAuthorName =  u"%nf %nm %nl"_s;
    inline static const QString sDefaultCoverLabel = u"%abbrs - %n2"_s;
    inline static const QString sDefaultBookTitle = u"(%abbrs %n2) %b"_s;

    QString sName;
    QString sCurrentTool;

    QString sEmail;
    QString sEmailFrom;
    QString sEmailSubject;
    QString sEmailServer;
    QString sEmailUser;
    QString sEmailPassword;
    QString sDevicePath;
    QString sExportFileName;
    QString sUserCSS;
    QString sBookSeriesTitle;
    QString sAuthorSring;
    QString sCoverLabel;
    QString sSendTo;

    BookFormat format;
    Converter converter;
    quint16 nEmailServerPort;
    quint8 nEmailPause;
    quint8 nMaxCaptionLevel;
    quint8 nContentPlacement;
    quint8 nFootNotes;
    quint8 nEmailConnectionType;
    quint8 nHyphenate;
    quint8 nVignette;
    bool bDefault;
    bool bOriginalFileName;
    bool bPostprocessingCopy;
    bool bDropCaps;
    bool bJoinSeries;
    bool bUserCSS;
    bool bSplitFile;
    bool bBreakAfterCupture;
    bool bAnnotation;
    bool bAskPath;
    bool bTransliteration;
    bool bRemovePersonal;
    bool bRepairCover;
    bool bMlToc;
    bool bSeriesTranslit;
    bool bAuthorTranslit;
    bool bCreateCover;
    bool bCreateCoverAlways;
    bool bAddCoverLabel;
    bool bUseForHttp;
    std::vector<FontExportOptions> vFontExportOptions;
};

struct Options
{
    void setDefault();
    void setExportDefault();
    void Load(QSharedPointer<QSettings> pSettings);
    void Save(QSharedPointer<QSettings> pSettings);
    void readPasswords();
    void savePasswords();

    static QByteArray passwordToHash(const QString& password, const QByteArray &salt);
    static QByteArray generateSalt();

    QString sAlphabetName;
    QString sUiLanguageName;
    QString sDatabasePath;

    qint64 nCacheSize;

    QString sSidebarFontFamaly;
    QString sBooksListFontFamaly;
    QString sBookInfoFontFamaly;
    QString sAnnotationFontFamaly;
    quint8 nSidebarFontSize;
    quint8 nBooksListFontSize;
    quint8 nBookInfoFontSize;
    quint8 nAnnotationFontSize;
    bool bUseSytemFonts;

    qint8 nIconTray;
    bool bTrayColor;
    bool bShowDeleted;
    bool bUseTag;
    bool bShowSplash;
    bool bStorePosition;
    bool bCloseDlgAfterExport;
    bool bUncheckAfterExport;
    bool bExtendedSymbols;
    bool bGuiAsyncInfo;

#ifdef USE_HTTSERVER
    const static ushort nDefaultHttpPort = 8080;
    const static ushort  nDefaultProxyPort = 8080;

    QString sOpdsUser;
    QByteArray baOpdsPasswordHash;
    QByteArray baOpdsPasswordSalt;
    QString sProxyHost;
    QString sProxyUser;
    QString sProxyPassword;
    QString sBaseUrl;
    QString sCertPath;
    QString sKeyPath;
    quint16 nHttpPort;
    quint16 nOpdsBooksPerPage;
    quint16 nProxyPort;
    quint8 nProxyType;
    bool bOpdsEnable;
    bool bOpdsShowCover;
    bool bOpdsShowAnotation;
    bool bOpdsNeedPassword;
#endif

    std::unordered_map<QString, QString> applications;
    std::unordered_map<QString, ToolsOptions> tools;
    std::vector<ExportOptions> vExportOptions;
    std::vector<QString> vFavoriteLanguges;

private:
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
    static constexpr qsizetype nPasswordSaltSize_ = 24;
    static constexpr quint64 nPasswordHashSize_ = 48;
#else
    static constexpr int nPasswordSaltSize_ = 8;
    static constexpr quint64 nPasswordHashSize_ = 20;
#endif

};

namespace g {
    inline Options options;
    inline bool bVerbose;
    inline bool bTray;
    inline bool bUseGui;
}



#endif // OPTIONS_H

#include "options.h"

#include <QFileInfo>
#include <QStringBuilder>
#include <QSharedPointer>
#include <QFont>
#include <algorithm>
#include <unordered_set>
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
#include <QPasswordDigestor>
#endif
#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
#include <QRandomGenerator>
#endif

using enum BookFormat;
using enum Converter;

#ifdef USE_QTKEYCHAIN
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <qt6keychain/keychain.h>
#else
#include <qt5keychain/keychain.h>
#endif
#endif //USE_QTKEYCHAIN

#ifndef USE_QTKEYCHAIN
static const quint8 key[] = {1,65,245,245,235,2,34,61,0,32,54,12,66};
QString encodeStr(const QString& str)
{
    QByteArray arr(str.toUtf8());
    quint32 index = 0;
    for(int i = 0; i<arr.size(); i++)
    {
        arr[i] = arr[i] ^ key[index];
        index++;
        if(index >= sizeof(key) / sizeof(quint32))
            index = 0;
    }

    return QStringLiteral("#-#") + QString::fromLatin1(arr.toBase64());
}

QString decodeStr(const QString &str)
{
    if(str.left(3) != u"#-#")
        return str;
    QByteArray arr = QByteArray::fromBase64(str.mid(3).toLatin1());
    quint32 index = 0;
    for(int i =0; i<arr.size(); i++)
    {
        arr[i] = arr[i] ^ key[index];
        index++;
        if(index >= sizeof(key) / sizeof(quint32))
            index = 0;
    }
    return QString::fromUtf8(arr);
}
#endif

QByteArray Options::generateSalt()
{
    QByteArray salt;
    salt.resize(nPasswordSaltSize_);  // Размер соли

    // Заполняем соль случайными данными
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
    QRandomGenerator::global()->fillRange(reinterpret_cast<quint64*>(salt.data()), salt.size()/sizeof(quint64));
#else
    qsrand(QTime::currentTime().msec());
    for(int i=0; i<salt.size(); i++)
        salt[i] = qrand();
#endif
    return salt;
}

QByteArray Options::passwordToHash(const QString& password, const QByteArray &salt)
{
    const int iterations = 4046;
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    QByteArray derivedKey = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha512, password.toUtf8(), salt, iterations, nPasswordHashSize_);
#else
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(password.toUtf8());
    hash.addData( salt);
    QByteArray key = hash.result();
    for (int i = 1; i < iterations; i++) {
        hash.reset();
        hash.addData(
            key);
        key = hash.result();
    }
    QByteArray derivedKey = key.left(nPasswordHashSize_);
#endif
    return derivedKey;
}


ExportOptions::ExportOptions()
{

}

ExportOptions::ExportOptions(const QString &_sName, BookFormat _OtputFormat, Converter _converter, bool _bDefault)
{
    sName = _sName;
    format = _OtputFormat;
    converter = _converter;
    bDefault = _bDefault;
    sSendTo = u"device"_s;
    nEmailServerPort = 25;
    bPostprocessingCopy = false;
    bOriginalFileName = false;
    sExportFileName = sDefaultEexpFileName;
    nEmailPause = 5;
    nEmailConnectionType = 0;
    bDropCaps = false;
    bJoinSeries = false;
    nHyphenate = 0;
    nVignette = 0;
    bUserCSS = false;
    bSplitFile = true;
    bBreakAfterCupture = true;
    bAnnotation = false;
    nFootNotes = 0;
    bAskPath = true;
    bTransliteration = false;
    bRemovePersonal = false;
    bRepairCover = true;
    bMlToc = true;
    nMaxCaptionLevel = 2;
    bSeriesTranslit = false;
    bAuthorTranslit = false;
    bCreateCover = false;
    bCreateCoverAlways = false;
    bAddCoverLabel = false;
    bUseForHttp = true;
    nContentPlacement = 0;
    vFontExportOptions.resize(1);
    FontExportOptions *pFontExportOptions = &vFontExportOptions[0];
    pFontExportOptions->bUse = true;
    pFontExportOptions->nTag = 2;  //"Dropcaps"
    pFontExportOptions->sFont = sDefaultDropcapsFont;
    pFontExportOptions->nFontSize = 300;
}

void ExportOptions::Save(QSharedPointer<QSettings> pSettings, bool bSavePasswords)
{
    pSettings->setValue(u"ExportName"_s, sName);
    if(bSavePasswords)
    {
        pSettings->setValue(u"Default"_s, bDefault);
        pSettings->setValue(u"Email"_s, sEmail);
        pSettings->setValue(u"from_email"_s, sEmailFrom);
        pSettings->setValue(u"mail_subject"_s, sEmailSubject);
        pSettings->setValue(u"EmailServer"_s, sEmailServer);
        pSettings->setValue(u"EmailPort"_s, nEmailServerPort);
        pSettings->setValue(u"EmailUser"_s, sEmailUser);
        pSettings->setValue(u"PostprocessingCopy"_s, bPostprocessingCopy);
        pSettings->setValue(u"DevicePath"_s, sDevicePath);
        pSettings->setValue(u"PauseMail"_s, nEmailPause);
        pSettings->setValue(u"ConnectionType"_s, nEmailConnectionType);
        pSettings->setValue(u"sendTo"_s, sSendTo);
        pSettings->setValue(u"current_tool"_s, sCurrentTool);
    }
    pSettings->setValue(u"askPath"_s, bAskPath);
    pSettings->setValue(u"originalFileName"_s, bOriginalFileName);
    pSettings->setValue(u"ExportFileName"_s, sExportFileName);
    pSettings->setValue(u"OutputFormat"_s, static_cast<quint32>(format));
    pSettings->setValue(u"converter"_s, static_cast<quint32>(converter));
    pSettings->setValue(u"UseForHttpServer"_s, bUseForHttp);
    pSettings->setValue(u"dropcaps"_s, bDropCaps);
    pSettings->setValue(u"join_series"_s, bJoinSeries);
    pSettings->setValue(u"hyphenate"_s, nHyphenate);
    pSettings->setValue(u"Vignette"_s, nVignette);
    pSettings->setValue(u"userCSS"_s, bUserCSS);
    pSettings->setValue(u"UserCSStext"_s, sUserCSS);
    pSettings->setValue(u"split_file"_s, bSplitFile);
    pSettings->setValue(u"break_after_cupture"_s, bBreakAfterCupture);
    pSettings->setValue(u"annotation"_s, bAnnotation);
    pSettings->setValue(u"footnotes"_s, nFootNotes);
    pSettings->setValue(u"transliteration"_s, bTransliteration);
    pSettings->setValue(u"removePersonal"_s, bRemovePersonal);
    pSettings->setValue(u"repairCover"_s, bRepairCover);
    pSettings->setValue(u"ml_toc"_s, bMlToc);
    pSettings->setValue(u"MAXcaptionLevel"_s, nMaxCaptionLevel);
    pSettings->setValue(u"authorTranslit"_s, bAuthorTranslit);
    pSettings->setValue(u"seriaTranslit"_s, bSeriesTranslit);
    pSettings->setValue(u"bookseriestitle"_s, sBookSeriesTitle);
    pSettings->setValue(u"authorstring"_s, sAuthorSring);
    pSettings->setValue(u"createCover"_s, bCreateCover);
    pSettings->setValue(u"createCoverAlways"_s, bCreateCoverAlways);
    pSettings->setValue(u"addCoverLabel"_s, bAddCoverLabel);
    pSettings->setValue(u"coverLabel"_s, sCoverLabel);
    pSettings->setValue(u"content_placement"_s, nContentPlacement);

    int countFont = vFontExportOptions.size();
    pSettings->beginWriteArray(u"fonts"_s, countFont);
    for (int iFont = 0; iFont < countFont; ++iFont)
    {
        pSettings->setArrayIndex(iFont);
        FontExportOptions &fontExportOptions = vFontExportOptions[iFont];

        pSettings->setValue(u"use"_s, fontExportOptions.bUse);
        pSettings->setValue(u"tag"_s, fontExportOptions.nTag);
        if(bSavePasswords)
        {
            pSettings->setValue(u"font"_s, fontExportOptions.sFont);
            pSettings->setValue(u"font_b"_s, fontExportOptions.sFontB);
            pSettings->setValue(u"font_i"_s, fontExportOptions.sFontI);
            pSettings->setValue(u"font_bi"_s, fontExportOptions.sFontBI);
        }
        else
        {
            pSettings->setValue(u"font"_s, QFileInfo(fontExportOptions.sFont).fileName());
            pSettings->setValue(u"font_b"_s, QFileInfo(fontExportOptions.sFontB).fileName());
            pSettings->setValue(u"font_i"_s, QFileInfo(fontExportOptions.sFontI).fileName());
            pSettings->setValue(u"font_bi"_s, QFileInfo(fontExportOptions.sFontBI).fileName());
        }
        pSettings->setValue(u"fontSize"_s, fontExportOptions.nFontSize);
    }
    pSettings->endArray();
}

void ExportOptions::Load(QSharedPointer<QSettings> pSettings)
{
    QString HomeDir;
    if(QStandardPaths::standardLocations(QStandardPaths::HomeLocation).count()>0)
        HomeDir = QStandardPaths::standardLocations(QStandardPaths::HomeLocation).at(0);

    sName = pSettings->value(u"ExportName"_s).toString();
    bDefault = pSettings->value(u"Default"_s, false).toBool();
    sEmail = pSettings->value(u"Email"_s).toString();
    sEmailFrom = pSettings->value(u"from_email"_s).toString();
    sEmailSubject = pSettings->value(u"mail_subject"_s).toString();
    sEmailServer = pSettings->value(u"EmailServer"_s).toString();
    nEmailServerPort = pSettings->value(u"EmailPort"_s, 25).toUInt();
    sEmailUser = pSettings->value(u"EmailUser"_s).toString();
#ifndef USE_QTKEYCHAIN
    sEmailPassword =  decodeStr(pSettings->value(u"EmailPassword"_s).toString()); //TO DO: удалить позже
#endif
    bPostprocessingCopy = pSettings->value(u"PostprocessingCopy"_s, false).toBool();
    sDevicePath = pSettings->value(u"DevicePath"_s,HomeDir).toString();
    bOriginalFileName = pSettings->value(u"originalFileName"_s, false).toBool();
    sExportFileName = pSettings->value(u"ExportFileName"_s, sDefaultEexpFileName).toString();
    nEmailPause = pSettings->value(u"PauseMail"_s, 5).toUInt();
    nEmailConnectionType = pSettings->value(u"ConnectionType"_s, 0).toUInt();
    bDropCaps = pSettings->value(u"dropcaps"_s, false).toBool();
    bJoinSeries = pSettings->value(u"join_series"_s, false).toBool();
    nHyphenate = pSettings->value(u"hyphenate"_s, 0).toUInt();
    nVignette = pSettings->value(u"Vignette"_s, 0).toUInt();
    bUserCSS = pSettings->value(u"userCSS"_s, false).toBool();
    sUserCSS = pSettings->value(u"UserCSStext"_s, u""_s).toString();
    bSplitFile = pSettings->value(u"split_file"_s, true).toBool();
    QVariant varOutputFormat = pSettings->value(u"OutputFormat"_s);
    QVariant varConverter = pSettings->value(u"converter"_s);
    format = varOutputFormat.value<BookFormat>();
    converter = varConverter.value<Converter>();
    //временный блок
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    if(sName.contains(u"EPUB"_s) && !(BookFormats(format)&(epub2|epub3)))
        format = epub2;
    else if(sName.contains(u"AZW") && !(BookFormats(format)&(azw3|azw8)) && (g::converterInstalled[kindlegen] || g::converterInstalled[fbc]))
        format = azw3;
    else if(sName.contains(u"MOBI") && !(BookFormats(format)&(mobi|mobi7)) && g::converterInstalled[kindlegen])
        format = mobi;
#else //QT_VERSION
    if(sName.contains(u"EPUB"_s) && !(format&(epub2|epub3)))
        format = epub2;
    else if(sName.contains(u"AZW") && !(format&(azw3|azw8)) && (g::converterInstalled[kindlegen] || g::converterInstalled[fbc]))
        format = azw3;
    else if(sName.contains(u"MOBI") && !(format&(mobi|mobi7)) && g::converterInstalled[kindlegen])
        format = mobi;
#endif //QT_VERSION
    //

    if(varOutputFormat.isNull() || !g::stringFormat.contains(format)){
        if(sName.contains(u"EPUB"_s))
            format = epub2;
        else if(sName.contains(u"AZW") && (g::converterInstalled[kindlegen] || g::converterInstalled[fbc]))
            format = azw3;
        else if(sName.contains(u"MOBI") && g::converterInstalled[kindlegen])
            format = mobi;
        else
            format = asis;
    }
    if(varConverter.isNull() || !g::converterInstalled.contains(converter) || !g::converterInstalled.at(converter))
        converter = none;

    bool bOk = std::ranges::any_of(g::conversions, [&](const auto &entry){
        const auto &[c,i,e] = entry;
        return (converter == c) && g::converterInstalled.at(c) && e&format;
    });
    if(!bOk){
        for(const auto &[c,i,e] :g::conversions){
            if(g::converterInstalled.at(c) && e&format){
                converter = c;
                bOk = true;
                break;
            }
        }
    }
    if(!bOk){
        format = asis;
        converter = none;
    }

    bUseForHttp = pSettings->value(u"UseForHttpServer"_s, true).toBool();
    bBreakAfterCupture = pSettings->value(u"break_after_cupture"_s, true).toBool();
    bAnnotation = pSettings->value(u"annotation"_s, false).toBool();
    nFootNotes = pSettings->value(u"footnotes"_s, 0).toUInt();
    bAskPath = pSettings->value(u"askPath"_s, true).toBool();
    bTransliteration = pSettings->value(u"transliteration"_s, false).toBool();
    bRemovePersonal = pSettings->value(u"removePersonal"_s, false).toBool();
    bRepairCover = pSettings->value(u"repairCover"_s, true).toBool();
    bMlToc = pSettings->value(u"ml_toc"_s, true).toBool();
    nMaxCaptionLevel = pSettings->value(u"MAXcaptionLevel"_s, 2).toUInt();
    bSeriesTranslit = pSettings->value(u"seriaTranslit"_s, false).toBool();
    bAuthorTranslit = pSettings->value(u"authorTranslit"_s, false).toBool();
    sBookSeriesTitle = pSettings->value(u"bookseriestitle"_s).toString();
    sAuthorSring = pSettings->value(u"authorstring"_s).toString();
    bCreateCover = pSettings->value(u"createCover"_s, false).toBool();
    bCreateCoverAlways = pSettings->value(u"createCoverAlways"_s, false).toBool();
    bAddCoverLabel = pSettings->value(u"addCoverLabel"_s, false).toBool();
    sCoverLabel = pSettings->value(u"coverLabel"_s).toString();
    sSendTo = pSettings->value(u"sendTo"_s, u"device"_s).toString();
    sCurrentTool = pSettings->value(u"current_tool"_s).toString();
    nContentPlacement = pSettings->value(u"content_placement"_s, 0).toUInt();
    int countFonts = pSettings->beginReadArray(u"fonts"_s);
    vFontExportOptions.resize(countFonts);
    for(int i=0; i<countFonts; i++)
    {
        pSettings->setArrayIndex(i);
        FontExportOptions &fontExport = vFontExportOptions[i];
        fontExport.bUse = pSettings->value(u"use"_s).toBool();
        fontExport.nTag = pSettings->value(u"tag"_s).toInt(),
        fontExport.sFont = pSettings->value(u"font"_s).toString(),
        fontExport.sFontB = pSettings->value(u"font_b"_s).toString(),
        fontExport.sFontI = pSettings->value(u"font_i"_s).toString(),
        fontExport.sFontBI = pSettings->value(u"font_bi"_s).toString(),
        fontExport.nFontSize = pSettings->value(u"fontSize"_s, 100).toInt();
    }
    pSettings->endArray();
}

void Options::setDefault(){
    bShowDeleted = false;
    bUseTag = true;
    bShowSplash = true;
    bStorePosition = true;
    sUiLanguageName = QLocale::system().name();
    sAlphabetName = sUiLanguageName.left(2);
    setLocale(sUiLanguageName);
    QString sAppDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    sDatabasePath = sAppDir + u"/freeLib.sqlite"_s;
    nIconTray = 0;
    bTrayColor = true;
    bCloseDlgAfterExport = true;
    bUncheckAfterExport = true;
    bExtendedSymbols = false;
    bGuiAsyncInfo = true;
#ifdef USE_HTTSERVER
    bOpdsEnable = false;
    bOpdsShowCover = true;
    bOpdsShowAnotation = true;
    bOpdsNeedPassword = false;
    sOpdsUser = u""_s;
    baOpdsPasswordSalt.clear();
    baOpdsPasswordHash.clear();
    nHttpPort = nDefaultHttpPort;
    nOpdsBooksPerPage = 15;
    nProxyType = 0;
    nProxyPort = nDefaultProxyPort;
    sProxyHost = u""_s;
    sProxyUser = u""_s;
    sProxyPassword = u""_s;
#endif
    setExportDefault();
    tools.emplace(u"zip"_s, ToolsOptions{u"zip"_s, u"-9 -mj %f.zip %f"_s});
    bUseSytemFonts = true;
    QFont fontApp = QGuiApplication::font();
    QString sFontFamaly = fontApp.family();
    auto nSize = fontApp.pointSize();
    sSidebarFontFamaly = sFontFamaly;
    nSidebarFontSize = nSize;
    sBooksListFontFamaly = sFontFamaly;
    nBooksListFontSize = nSize;
    sBookInfoFontFamaly= sFontFamaly;
    nBookInfoFontSize = nSize;
    sAnnotationFontFamaly = sFontFamaly;
    nAnnotationFontSize = nSize;
}

void Options::setExportDefault()
{
    vExportOptions.clear();
    vExportOptions.reserve(4);

    vExportOptions.emplace_back(QApplication::tr("Save as is"), asis, none,  true);
    BookFormats formatAdded;
    BookFormats formatToAdd = epub2|azw3|pdf;
    for(quint32 bit = 0; bit < 31u; ++bit){
        BookFormat f = BookFormat(quint32{1} << bit);
        if(!(formatToAdd&f) || formatAdded&f) continue;
        for(auto &[c,i,e] :g::conversions){
            if(e&f  && g::converterInstalled.at(c)){
                vExportOptions.emplace_back(QApplication::tr("Save as ") + g::stringFormat.at(f).toUpper(), f, c, false);
                formatAdded |= f;
                break;
            }
        }
    }
}

void Options::Load(QSharedPointer<QSettings> pSettings)
{
    bShowDeleted = pSettings->value(u"ShowDeleted"_s, false).toBool();
    bUseTag = pSettings->value(u"use_tag"_s, true).toBool();
    bShowSplash = !pSettings->value(u"no_splash"_s, false).toBool();
    bStorePosition = pSettings->value(u"store_position"_s, true).toBool();
    sAlphabetName = pSettings->value(u"localeABC"_s, QLocale::system().name().left(2)).toString();
    sUiLanguageName = pSettings->value(u"localeUI"_s, QLocale::system().name()).toString();
    QString sAppDir = QStandardPaths::standardLocations(QStandardPaths::AppDataLocation).constFirst();
    sDatabasePath = pSettings->value(u"database_path"_s, QString(sAppDir + u"/freeLib.sqlite"_s)).toString();
    nIconTray = pSettings->value(u"tray_icon"_s, 0).toInt();
    bTrayColor = pSettings->value(u"tray_color"_s, 0).toBool();
    bCloseDlgAfterExport = pSettings->value(u"CloseExpDlg"_s, true).toBool();
    bUncheckAfterExport = pSettings->value(u"uncheck_export"_s, true).toBool();
    bExtendedSymbols = pSettings->value(u"extended_symbols"_s, false).toBool();
#if QT_VERSION >= QT_VERSION_CHECK(6, 1, 0)
    bGuiAsyncInfo = pSettings->value(u"ui.info.async"_s, true).toBool();
#else
    bGuiAsyncInfo = false;
#endif
#ifdef USE_HTTSERVER
    bOpdsEnable = pSettings->value(u"OPDS_enable"_s, false).toBool();
    bOpdsShowCover = pSettings->value(u"srv_covers"_s, true).toBool();
    bOpdsShowAnotation = pSettings->value(u"srv_annotation"_s, true).toBool();
    bOpdsNeedPassword = pSettings->value(u"HTTP_need_pasword"_s, false).toBool();
    sOpdsUser = pSettings->value(u"HTTP_user"_s).toString();
    QString sSaltHashPassword = pSettings->value(u"httpPassword"_s).toString();
    if(!sSaltHashPassword.isEmpty()){
        auto vPassword = sSaltHashPassword.split(u":"_s);
        if(vPassword.size() == 2){
            baOpdsPasswordSalt = QByteArray::fromBase64(vPassword[0].toLatin1());
            baOpdsPasswordHash = QByteArray::fromBase64(vPassword[1].toLatin1());
            if(baOpdsPasswordSalt.size() != nPasswordSaltSize_ || baOpdsPasswordHash.size() != nPasswordHashSize_){
                baOpdsPasswordSalt.clear();
                baOpdsPasswordHash.clear();
            }
        }
    }else{
        QString sHttpPassword = pSettings->value(u"HTTP_password"_s).toString();
        if(!sHttpPassword.isEmpty()){
            baOpdsPasswordSalt = generateSalt();
            baOpdsPasswordHash = passwordToHash(sHttpPassword, baOpdsPasswordSalt);
            pSettings->setValue(u"httpPassword"_s, QString(baOpdsPasswordSalt.toBase64()) + u":"_s + QString(baOpdsPasswordHash.toBase64()));
            pSettings->remove(u"HTTP_password"_s);
        }
    }
    sBaseUrl = pSettings->value(u"BaseUrl"_s).toString();
    if(sBaseUrl.endsWith(u"/"))
        sBaseUrl.chop(1);
    sCertPath = pSettings->value(u"net.sslcert").toString();
    sKeyPath = pSettings->value(u"net.sslkey").toString();
    nHttpPort = pSettings->value(u"portHttp"_s, 0).toInt();
    if(nHttpPort>0){
        pSettings->setValue(u"net.port"_s, nHttpPort);
        pSettings->remove(u"portHttp"_s);
    }else
        nHttpPort = pSettings->value(u"net.port"_s, nDefaultHttpPort).toInt();
    nOpdsBooksPerPage = pSettings->value(u"books_per_page"_s, 15).toInt();
    nProxyType = pSettings->value(u"proxy_type"_s, 0).toInt();
    nProxyPort = pSettings->value(u"proxy_port"_s, nDefaultProxyPort).toInt();
    sProxyHost = pSettings->value(u"proxy_host"_s).toString();
    sProxyUser = pSettings->value(u"proxy_password"_s).toString(); //TO DO: удалить позже
    sProxyPassword = pSettings->value(u"proxy_user"_s).toString();
#endif
    nCacheSize = pSettings->value(u"CacheSize"_s, 10).toLongLong()*1024*1024;

    int count = pSettings->beginReadArray(u"application"_s);
    for(int i=0; i<count; i++)
    {
        pSettings->setArrayIndex(i);
        QString sExt = pSettings->value(u"ext"_s).toString();
        QString sApp = pSettings->value(u"app"_s).toString();
        applications[sExt] = sApp;
    }
    pSettings->endArray();

    count = pSettings->beginReadArray(u"tools"_s);
    for(int i=0; i<count; i++)
    {
        pSettings->setArrayIndex(i);
        QString sName = pSettings->value(u"name"_s).toString();
        QString sPath = pSettings->value(u"path"_s).toString();
        QString sArgs = pSettings->value(u"args"_s).toString();
        tools[sName].sPath = sPath;
        tools[sName].sArgs = sArgs;
    }
    pSettings->endArray();

    if(g::bUseGui){
        QFont fontApp = QGuiApplication::font();
        bUseSytemFonts = pSettings->value(u"ui.font.usesystem"_s, true).toBool();
        sSidebarFontFamaly = pSettings->value(u"ui.font.sidebar"_s, fontApp.family()).toString();
        nSidebarFontSize = pSettings->value(u"ui.font.size.sidebar"_s, fontApp.pointSize()).toUInt();
        sBooksListFontFamaly = pSettings->value(u"ui.font.bookslist"_s, fontApp.family()).toString();
        nBooksListFontSize = pSettings->value(u"ui.font.size.bookslist"_s, fontApp.pointSize()).toUInt();
        sBookInfoFontFamaly = pSettings->value(u"ui.font.bookinfo"_s, fontApp.family()).toString();
        nBookInfoFontSize = pSettings->value(u"ui.font.size.bookinfo"_s, fontApp.pointSize()).toUInt();
        sAnnotationFontFamaly = pSettings->value(u"ui.font.annotation"_s, fontApp.family()).toString();
        nAnnotationFontSize = pSettings->value(u"ui.font.size.annotation"_s, fontApp.pointSize()).toUInt();
    }

    count = pSettings->beginReadArray(u"export"_s);
    vExportOptions.resize(count);
    std::unordered_set<BookFormat> httpFormats;
    for(int i=0; i<count; i++)
    {
        pSettings->setArrayIndex(i);
        auto &exportOptions = vExportOptions[i];
        exportOptions.Load(pSettings);
#ifdef USE_HTTSERVER
        if(httpFormats.contains(exportOptions.format) && exportOptions.bUseForHttp)
            exportOptions.bUseForHttp = false;
        else
            httpFormats.insert(exportOptions.format);
#endif
    }
    pSettings->endArray();
    auto listFavoriteLang = pSettings->value(u"favoriteLanguges"_s).toStringList();
    std::ranges::copy(listFavoriteLang, std::back_inserter(vFavoriteLanguges));
}

void Options::Save(QSharedPointer<QSettings> pSettings)
{
    int countExport = vExportOptions.size();
    pSettings->beginWriteArray(u"export"_s, countExport);
    for(int iExport=0; iExport<countExport; iExport++){
        pSettings->setArrayIndex(iExport);
        vExportOptions[iExport].Save(pSettings);
    }
    pSettings->endArray();

    pSettings->setValue(u"localeUI"_s, sUiLanguageName);
    pSettings->setValue(u"localeABC"_s, sAlphabetName);
    pSettings->setValue(u"database_path"_s, sDatabasePath);
    pSettings->setValue(u"ShowDeleted"_s, bShowDeleted);
    pSettings->setValue(u"use_tag"_s, bUseTag);
    pSettings->setValue(u"no_splash"_s, !bShowSplash);
    pSettings->setValue(u"store_position"_s, bStorePosition);
    if(!g::bTray)
        pSettings->setValue(u"tray_icon"_s, nIconTray);
    pSettings->setValue(u"tray_color"_s, bTrayColor);
    pSettings->setValue(u"CloseExpDlg"_s,bCloseDlgAfterExport);
    pSettings->setValue(u"uncheck_export"_s,bUncheckAfterExport);
    pSettings->setValue(u"extended_symbols"_s, bExtendedSymbols);
    pSettings->setValue(u"ui.info.async"_s, bGuiAsyncInfo);
#ifdef USE_HTTSERVER
    pSettings->setValue(u"OPDS_enable"_s, bOpdsEnable);
    pSettings->setValue(u"HTTP_need_pasword"_s, bOpdsNeedPassword);
    pSettings->setValue(u"HTTP_user"_s, sOpdsUser);
    pSettings->setValue(u"httpPassword"_s, QString(baOpdsPasswordSalt.toBase64()) + u":"_s + QString(baOpdsPasswordHash.toBase64()));
    pSettings->setValue(u"BaseUrl"_s, sBaseUrl);
    pSettings->setValue(u"net.sslcert"_s, sCertPath);
    pSettings->setValue(u"net.sslkey"_s, sKeyPath);
    pSettings->setValue(u"srv_annotation"_s, bOpdsShowAnotation);
    pSettings->setValue(u"srv_covers"_s, bOpdsShowCover);
    pSettings->setValue(u"net.port"_s, nHttpPort);
    pSettings->setValue(u"books_per_page"_s, nOpdsBooksPerPage);
    pSettings->setValue(u"proxy_type"_s, nProxyType);
    pSettings->setValue(u"proxy_port"_s, nProxyPort);
    pSettings->setValue(u"proxy_user"_s, sProxyUser);
    pSettings->setValue(u"proxy_host"_s, sProxyHost);
#endif

    pSettings->beginWriteArray(u"application"_s);
    int index = 0;
    for(const auto &iApp :applications)
    {
        pSettings->setArrayIndex(index);
        pSettings->setValue(u"ext"_s, iApp.first);
        pSettings->setValue(u"app"_s, iApp.second);
        ++index;
    }
    pSettings->endArray();

    pSettings->beginWriteArray(u"tools"_s);
    index = 0;
    for(const auto &[sToolName, tool] :tools){
        pSettings->setArrayIndex(index);
        pSettings->setValue(u"name"_s, sToolName);
        pSettings->setValue(u"path"_s, tool.sPath);
        pSettings->setValue(u"args"_s, tool.sArgs);
        ++index;
    }
    pSettings->endArray();

    pSettings->setValue(u"ui.font.usesystem"_s, bUseSytemFonts);
    pSettings->setValue(u"ui.font.sidebar"_s, sSidebarFontFamaly);
    pSettings->setValue(u"ui.font.size.sidebar"_s, nSidebarFontSize);
    pSettings->setValue(u"ui.font.bookslist"_s, sBooksListFontFamaly);
    pSettings->setValue(u"ui.font.size.bookslist"_s, nBooksListFontSize);
    pSettings->setValue(u"ui.font.bookinfo"_s, sBookInfoFontFamaly);
    pSettings->setValue(u"ui.font.size.bookinfo"_s, nBookInfoFontSize);
    pSettings->setValue(u"ui.font.annotation"_s, sAnnotationFontFamaly);
    pSettings->setValue(u"ui.font.size.annotation"_s, nAnnotationFontSize);
}

void Options::readPasswords()
{
#ifdef USE_QTKEYCHAIN
    QKeychain::ReadPasswordJob job(u"freelib"_s);
    job.setAutoDelete(false);
    QEventLoop loop;
    job.connect( &job, &QKeychain::ReadPasswordJob::finished, &loop, &QEventLoop::quit );
#ifdef USE_HTTSERVER
    job.setKey(u"proxy"_s);
    job.start();
    loop.exec();
    switch(job.error()){
    case QKeychain::NoError:
        sProxyPassword = job.textData();
        break;
    case QKeychain::EntryNotFound:
        break;
    default:
        LogWarning << "Error read password " <<  job.errorString();
    }
#endif //USE_HTTSERVER
    int countExport = vExportOptions.size();
    for(int iExport=0; iExport<countExport; iExport++){
        if(vExportOptions[iExport].sSendTo == u"e-mail"){
            job.setKey(u"smtp_"_s + QString::number(iExport+1));
            job.start();
            loop.exec();
            if (!job.error())
                vExportOptions[iExport].sEmailPassword = job.textData();
        }
    }
#else //USE_QTKEYCHAIN
    auto settings = GetSettings();
#ifdef USE_HTTSERVER
    settings->setValue(u"proxy_password"_s, sProxyPassword);
#endif //USE_HTTSERVER
    settings->beginReadArray(u"export"_s);
    int countExport = vExportOptions.size();
    for(int iExport=0; iExport<countExport; iExport++){
        if(vExportOptions[iExport].sSendTo == u"e-mail"){
            settings->setArrayIndex(iExport);
            vExportOptions[iExport].sEmailPassword = decodeStr(settings->value(u"EmailPassword"_s).toString());
        }
    }
    settings->endArray();
#endif //USE_QTKEYCHAIN
}

void Options::savePasswords()
{
#ifdef USE_QTKEYCHAIN
    QKeychain::WritePasswordJob job( u"freelib"_s );
    job.setAutoDelete(false);
    QEventLoop loop;
    job.connect( &job, &QKeychain::WritePasswordJob::finished, &loop, &QEventLoop::quit  );
#ifdef USE_HTTSERVER
    job.setKey(u"proxy"_s);
    job.setTextData( sProxyPassword );
    job.start();
    loop.exec();
    if (job.error()) [[unlikely]]
        LogWarning << "Error save password" << job.errorString();
#endif //USE_HTTSERVER
    int countExport = vExportOptions.size();
    for(int iExport=0; iExport<countExport; iExport++){
        if(vExportOptions[iExport].sSendTo == u"e-mail"){
            job.setKey(u"smtp_"_s + QString::number(iExport+1));
            job.setTextData(vExportOptions[iExport].sEmailPassword);
            job.start();
            loop.exec();
        }
    }
#else //USE_QTKEYCHAIN
    auto settings = GetSettings();
#ifdef USE_HTTSERVER
    sProxyPassword = settings->value(u"proxy_user"_s).toString();
#endif //USE_HTTSERVER
    int countExport = vExportOptions.size();
    settings->beginWriteArray(u"export"_s, countExport);
    for(int iExport=0; iExport<countExport; iExport++){
        if(vExportOptions[iExport].sSendTo == u"e-mail"){
            settings->setArrayIndex(iExport);
            settings->setValue(u"EmailPassword"_s, encodeStr(vExportOptions[iExport].sEmailPassword));
        }
    }
    settings->endArray();
#endif //USE_QTKEYCHAIN
}



#include "exportthread.h"

#include <QApplication>
#include <QTextStream>
#include <QTimer>
#include <QStringBuilder>
#include <QProcess>
#include <QFileInfo>
#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QUrl>
#include <unistd.h>

#ifdef USE_KIO
#include <KIO/Job>
#include <KIO/FileCopyJob>
#include <KIO/StatJob>
#include <KIO/MkdirJob>
#endif

#include <yaml-cpp/yaml.h>

#include "SmtpClient/src/smtpclient.h"
#include "SmtpClient/src/mimeattachment.h"
#include "SmtpClient/src/mimetext.h"
#include "qarchive.h"

#include "fb2mobi/fb2mobi.h"
#include "utilites.h"
#include "bookfile.h"

using enum BookFormat;
using enum Converter;

QString validateFileName(QString str)
{
    if(!g::options.bExtendedSymbols)
    {
        str = str.replace('\"', '\'');
        static const QRegularExpression re(u"[?!*<>|]"_s);
        str.replace(re, u""_s);
    }
#ifdef Q_OS_MAC
    static const QRegularExpression re(u"[:]"_s);
    str = str.replace(re, u"_"_s);
#endif
    return str;
}

void validateFileName(QUrl &url)
{
    if(!g::options.bExtendedSymbols)
    {
        QString sPath = url.path();
        sPath = sPath.replace('\"', '\'');
        static const QRegularExpression re(u"[?!*<>|:]"_s);
        sPath.replace(re, u""_s);
        url.setPath(sPath);
    }
}

void generateFbcYaml()
{
    static QString sFbcYaml = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + u"/fbc.yaml"_s;
    if(QFile::exists(sFbcYaml))
        return;

    YAML::Node config;
    config["logging"]["file"]["level"] = "none";
    std::ostringstream oss;
    oss << config;

    QFile file(sFbcYaml);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        LogWarning << "Не удалось открыть файл для записи." << file.errorString();
        return;
    }

    QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#endif
    out << QString::fromStdString(oss.str());

}

ExportThread::ExportThread(const ExportOptions *pExportOptions) :
    QObject(nullptr)
{
    idLib_ = 0;
    pExportOptions_ = pExportOptions;
}

void ExportThread::start(uint idLib, const QString &path)
{
    stopped_.store(false, std::memory_order_relaxed);
    idLib_ = idLib;
    sExportDir_ = path;
    if(!g::libs[idLib].bLoaded)
        loadLibrary(idLib);
}

void ExportThread::start(const QString &_export_dir, const std::vector<uint> &vBooks, SendType send, qlonglong id_author)
{
    idLib_ = 0;
    stopped_.store(false, std::memory_order_relaxed);
    vBbooks_ = vBooks;
    send_type = send;
    IDauthor = id_author;
    sExportDir_ = RelativeToAbsolutePath(_export_dir);
}

QString BuildFileName(QString filename)
{
    return filename.replace('/', '.').replace('\\', '.').replace('*', '.').replace('|', '.').replace(':', '.').replace('?', '.')
            .replace('<', '.').replace('>', '.').replace('\"', '\'');
}

#ifdef USE_KIO
bool kioMkDir(const QUrl &dir)
{
    auto statJob = KIO::stat(dir, KIO::HideProgressInfo);
    statJob->start();
    statJob->exec();
    if (statJob->error()){
        QUrl upDir = dir;
        QString sPath = upDir.path();
        sPath = sPath.left(sPath.lastIndexOf(u'/', -2));
        if(sPath.isEmpty())
            return false;
        upDir.setPath(sPath);
        if( !kioMkDir(upDir) )
            return false;
        auto newDir = dir;
        sPath = newDir.path();
        if(sPath.at(sPath.length()-1) == u'/')
            sPath.chop(1);
        newDir.setPath(sPath);
        auto dirCreateJob = KIO::mkdir(newDir);
        dirCreateJob->start();
        dirCreateJob->exec();
        if(dirCreateJob->error()){
            LogWarning << dirCreateJob->errorString();
            return false;
        }
        return true;
    }else
        return true;
}
#endif

bool ExportThread::convert(const std::vector<QBuffer *> &vOutBuff, uint idLib, const QString &file_name, int count, uint idBook)
{
    SLib& lib = g::libs[idLib];
    Q_CHECK_PTR(pExportOptions_);
    QString tool_path,tool_arg;
    for(const auto &[sToolName, tool] :g::options.tools){
        if(sToolName == pExportOptions_->sCurrentTool)
        {
            tool_path = tool.sPath;
            tool_arg = tool.sArgs;
            break;
        }
    }

    QDir book_dir;
    QFileInfo fi(file_name);

    QString sTmpDir = QDir::tempPath();
    book_dir.mkpath(sTmpDir + u"/freeLib"_s);

    std::vector<QString> sOutFiles;
    int i = 0;
    QFile file;
    for(const QBuffer* buf: vOutBuff)
    {
        sOutFiles.emplace_back(sTmpDir % u"/freeLib/book%1."_s.arg(QString::number(i)) % fi.suffix());
        i++;
        QFile::remove(sOutFiles.back());
        file.setFileName(sOutFiles.back());
        if(file.open(QFile::WriteOnly)){
            file.write(buf->data());
            file.close();
        }else
            LogWarning << "Error open file:" << file.fileName();
    }
    if(sOutFiles.size() == 0) [[unlikely]]
        return false;
    QString sCurrentOutFile = sOutFiles.front();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    if( pExportOptions_->converter & (freeLib|kindlegen))
#else // QT_VERSION
    if( Converters(pExportOptions_->converter) & (freeLib|kindlegen))
#endif // QT_VERSION

    {
        fb2mobi conv(pExportOptions_, idLib);
        sCurrentOutFile = conv.convert(sOutFiles, idBook);
    }
    else if( pExportOptions_->converter == fbc)
    {
        QString sFormat = g::stringFormat.at(pExportOptions_->format);
        QString sExt = g::stringExt.at(pExportOptions_->format);
        QFileInfo fiSrc(sOutFiles.front());
        sCurrentOutFile = fiSrc.path() % u"/"_s % fiSrc.completeBaseName() % u"."_s % sExt;
        generateFbcYaml();
        static QString sFbcYaml = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + u"/fbc.yaml"_s;
        QStringList args = {u"convert"_s,u"-c"_s, sFbcYaml, u"--to"_s, sFormat, sOutFiles.front(), u"-o"_s, sCurrentOutFile};
        QProcess::execute(u"fbc"_s, args);
    }

    QString sBookFileName = fi.path() % u"/"_s % fi.completeBaseName() % u"."_s % QFileInfo(sCurrentOutFile).suffix();

    if(send_type == ST_Mail)
    {
       if(count > 1)
       {
           QEventLoop loop; QTimer::singleShot(pExportOptions_->nEmailPause*1000, &loop, &QEventLoop::quit); loop.exec();
       }
       SmtpClient smtp(pExportOptions_->sEmailServer, pExportOptions_->nEmailServerPort, (SmtpClient::ConnectionType)pExportOptions_->nEmailConnectionType);

       MimeMessage msg(true);
       msg.setHeaderEncoding(MimePart::Base64);
       EmailAddress sender(pExportOptions_->sEmailFrom, u""_s);
       msg.setSender(sender);
       EmailAddress to(pExportOptions_->sEmail, u""_s);
       msg.addRecipient(to);
       QString caption = pExportOptions_->sEmailSubject;
       msg.setSubject(caption.isEmpty() ?u"freeLib"_s :caption);

       QBuffer outbuff;
       QString FileName = sCurrentOutFile;
       if(FileName.isEmpty())
       {
           return false;
       }
       QFile book_file(FileName);
       if(!book_file.open(QFile::ReadOnly)) [[unlikely]]
       {
           LogWarning  << "Error open file name:" << FileName;
           return false;
       }
       outbuff.setData(book_file.readAll());
       book_file.close();
       MimeText *pText = new MimeText;
       QString onlyFileName = QFileInfo(sBookFileName).fileName();
       pText->setText(onlyFileName);
       msg.addPart(pText);
       msg.addPart(new MimeAttachment(outbuff.data(), onlyFileName));
       smtp.connectToHost();
       smtp.waitForReadyConnected();
       smtp.login(pExportOptions_->sEmailUser, pExportOptions_->sEmailPassword);
       smtp.waitForAuthenticated();
       smtp.sendMail(msg);
       if(!smtp.waitForMailSent()) [[unlikely]]
       {
           LogWarning << "Error send e-mail.";
           return false;
       }

       smtp.quit();
       return true;
    }
    else
    {
#ifdef USE_KIO
        QUrl urlDst = QUrl(sBookFileName, QUrl::TolerantMode);
#else
        sBookFileName = validateFileName(sBookFileName);
#endif
       if(!pExportOptions_->bPostprocessingCopy)
        {
#ifdef USE_KIO
           QUrl urlSrc = sCurrentOutFile;
           if(urlSrc.scheme().isEmpty())
               urlSrc.setScheme(u"file"_s);
           if(urlDst.scheme().isEmpty())
               urlDst.setScheme(u"file"_s);
           urlDst.setPath(sBookFileName);
           validateFileName(urlDst);
           if(!kioMkDir(urlDst.adjusted(QUrl::RemoveFilename))) [[unlikely]]{
               LogWarning << "Could not make dir:" << urlDst;
               return false;
           }
           KIO::FileCopyJob *jobCopy = KIO::file_move(urlSrc, urlDst.adjusted(QUrl::RemoveQuery), -1, KIO::Overwrite | KIO::HideProgressInfo );
           jobCopy->start();
           jobCopy->exec();
           if (jobCopy->error()) [[unlikely]]{
               LogWarning << jobCopy->errorString();
               return false;
           }

           auto statJob = KIO::stat(urlDst, KIO::HideProgressInfo);
           statJob->start();
           statJob->exec();
           if(tool_path.isEmpty())
               return !statJob->error();

#else //USE_KIO
           QDir dir(sBookFileName);
           dir.mkpath(book_dir.cleanPath(QFileInfo(sBookFileName).absolutePath()));
           QFile::remove(sBookFileName);
           QFile::rename(sCurrentOutFile, sBookFileName);
           if(tool_path.isEmpty())
               return QFileInfo::exists(sBookFileName);
#endif //USE_KIO
        }
        else
            sBookFileName = sCurrentOutFile;
        if(!tool_path.isEmpty())
        {
#ifdef USE_KIO
            QFileInfo fiTmp(urlDst.path());
#else
            QFileInfo fiTmp(sBookFileName);
#endif
            QString ex = lib.fillParams(tool_path, idBook, fiTmp);
            QStringList listArg = tool_arg.split(u" "_s);
            for(auto &arg :listArg)
               arg = lib.fillParams(arg, idBook, fiTmp);

            return (QProcess::execute(ex, listArg) == 0);
        }
    }
    return false;
}

void ExportThread::export_books()
{
    QDir dir = sExportDir_;
    if(!dir.exists())
        dir.mkdir(sExportDir_);

    const auto &lib = g::libs[g::idCurrentLib];
    if(pExportOptions_->bOriginalFileName && send_type != ST_Mail && pExportOptions_->format == asis)
    {
        QString LibPath = lib.path;
        for(auto idBook: vBbooks_)
        {
            QString archive, file;
            const SBook &book = lib.books.at(idBook);
            if(!book.sArchive.isEmpty())
            {
                archive = book.sArchive;
                archive.replace(u".inp"_s, u".zip"_s);
            }
            file = book.sName % u"."_s % book.sFormat;
            LibPath = RelativeToAbsolutePath(LibPath);
            archive = archive.replace('\\', '/');
            file = file.replace('\\', '/');
            if(archive.isEmpty())
            {
                QDir().mkpath(QFileInfo(dir.absolutePath() % u"/"_s % file).absolutePath());
                QFile().copy(LibPath % u"/"_s % file, dir.absolutePath() % u"/"_s + file);
                continue;
            }
            QArchive arc(LibPath % u"/"_s % archive);
            if(arc.filesCount() > 1)
            {
                QString out_dir = dir.absolutePath() % u"/"_s % archive.left( archive.length() - 4 );
                QDir().mkpath(out_dir);
                BookFile fileBook(g::idCurrentLib, idBook);

                QFile::remove(out_dir % u"/"_s % file);
                QFile outfile;
                outfile.setFileName(out_dir % u"/"_s % file);
                if(outfile.open(QFile::WriteOnly)){
                    outfile.write(fileBook.data());
                    outfile.close();
                }else
                    LogWarning << "Error open file:" << outfile.fileName();
            }
            else
            {
                QDir().mkpath(QFileInfo(dir.absolutePath() % u"/"_s % archive).absolutePath());
                QFile().copy(LibPath % u"/"_s % archive, dir.absolutePath() % u"/"_s % archive);
            }
            vSuccessfulExportBooks.push_back(idBook);
        }
        return;
    }

    std::vector<std::vector<uint> > vBbooksGroup;
    bool bNeedGroupSeries =
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        (pExportOptions_->format & (epub2 | azw3| mobi  | mobi7)) &&
#else // QT_VERSION
        (BookFormats(pExportOptions_->format) & (epub2 | azw3| mobi  | mobi7)) &&
#endif // QT_VERSION
            pExportOptions_->bJoinSeries;

    for(auto idBook: vBbooks_)
    {
        const SBook &book = lib.books.at(idBook);
        if(bNeedGroupSeries && !book.series.empty()){
            auto iBookGroup = std::ranges::find_if( vBbooksGroup,
                [&](const auto& group) {
                    const auto& groupSeries = lib.books.at(group.front()).series;
                    return !groupSeries.empty() && groupSeries.begin()->first == book.series.begin()->first;
                });

            if(iBookGroup != vBbooksGroup.end())
                iBookGroup->push_back(idBook);
            else{
                vBbooksGroup.emplace_back(std::vector<uint>());
                vBbooksGroup.back().push_back(idBook);
            }

        }else{
            vBbooksGroup.emplace_back(std::vector<uint>());
            vBbooksGroup.back().push_back(idBook);
        }
    }

#ifndef Q_OS_WIN
    auto nMaxFileName = pathconf(sExportDir_.toUtf8().data(), _PC_NAME_MAX);
#else
    auto nMaxFileName = PATH_MAX;
#endif
    if(nMaxFileName<0)
        nMaxFileName = 255;
    uint count = 0;
    for(const auto &vBooks: vBbooksGroup)
    {
        if(stopped_.load(std::memory_order_relaxed))
            break;
        std::vector<QBuffer*> vBuffers;
        QString sFileName;;
        for(auto idBook: vBooks)
        {
            QApplication::processEvents();
            count++;
            if(stopped_.load(std::memory_order_relaxed))
                break;
            vBuffers.push_back(new QBuffer(this));
            const SBook &book = lib.books.at(idBook);
            BookFile fileBook(g::idCurrentLib, idBook);
            QByteArray baBook = fileBook.data();
            vBuffers.back()->setData(baBook);
            if(baBook.size() == 0) [[unlikely]]
            {
                emit Progress(count * 100 / vBbooks_.size(), count);
                continue;
            }
            QString sFormat;
            if(book.sFormat.endsWith(u".zip") && book.sFormat.size()>4)
                sFormat = book.sFormat.left(book.sFormat.size()-4);
            else
                sFormat = fileBook.fileFormat();
            if(pExportOptions_->bOriginalFileName)
            {
                QString arh = book.sArchive;
                arh = arh.left(arh.length()-4);
                sFileName = arh.isEmpty() ?u""_s :u"%1/%2.%3"_s.arg(arh, book.sFile, sFormat);
            }
            else
            {
                sFileName = pExportOptions_->sExportFileName;
                if(sFileName.isEmpty())
                    sFileName = ExportOptions::sDefaultEexpFileName;
                QStringList listPartName = g::libs[g::idCurrentLib].fillParams(sFileName, idBook).split(u"/"_s);
                //Проверка и уменьшение длины имени файла до nMaxFileName байт
                for(int i = 0; i<listPartName.size(); i++){
                    auto &sPartName = listPartName[i];
                    int nSizeExt = i==listPartName.size()-1 ?book.sFormat.toUtf8().size() + 1 :0;
                    while(sPartName.toUtf8().size() + nSizeExt > nMaxFileName){
                        sPartName.chop(1);
                    }
                    if(i == 0)
                        sFileName = sPartName.trimmed();
                    else
                        sFileName += u"/"_s + sPartName.trimmed();
                }

                sFileName += u"."_s + sFormat;
                if(pExportOptions_->bTransliteration)
                    sFileName = Transliteration(sFileName);
            }

            sFileName = dir.path() % u"/"_s % sFileName;
        }

        if(convert(vBuffers, g::idCurrentLib, sFileName, count, vBooks[0]))
        {
            for(auto idBook: vBooks)
                vSuccessfulExportBooks.push_back(idBook);
        }
        emit Progress(count * 100 / vBbooks_.size(), count);
        for(auto buf: vBuffers)
            delete buf;
    }
}

void ExportThread::process()
{

    if(!vBbooks_.empty())
        export_books();
    if(idLib_ > 0)
        exportLib();

    emit End();
}

//1-  Авторы через двоеточие
//2-  жанр
//3-  Название
//4-  Серия
//5-  Номер книги в серии
//6-  файл
//7-  размер
//8-  иденификатор
//9-  удален
//10- формат файла
//11- дата добавления
//12- язык
//13- рейтинг (0-5)
//14- ключевые слова

void ExportThread::exportLib()
{
    std::unordered_map<uint, QString> tagsName;
    {
#if QT_VERSION >= QT_VERSION_CHECK(5, 13, 0)
        QSqlDatabase dbase = QSqlDatabase::cloneDatabase(u"libdb"_s, u"exportbdb"_s);
#else
        if(!QSqlDatabase::database(u"exportbdb"_s, false).isOpen())
        {
            openDB(u"exportbdb"_s);
        }
        QSqlDatabase dbase = QSqlDatabase::database(u"exportbdb"_s, false);
#endif

        if (!dbase.open()) [[unlikely]]
        {
            LogWarning << dbase.lastError().text();
            return;
        }
        QSqlQuery query(dbase);
        query.exec(u"SELECT id,name FROM tag"_s);
        while(query.next())
        {
            uint id = query.value(0).toUInt();
            QString sName = query.value(1).toString().trimmed();
            tagsName[id] = sName;
        }
    }
    QSqlDatabase::removeDatabase(u"exportbdb"_s);

    QString sTmpDir = QDir::tempPath() + u"/freeLib"_s;
    QString sInpxFile = sTmpDir + u"/freeLib.inp"_s;
    QString structure_file = sTmpDir + u"/structure.info"_s;
    QString version_file = sTmpDir + u"/version.info"_s;
    QString sCollectionFile = sTmpDir + u"/collection.info"_s;
    QDir().mkpath(sTmpDir);
    QFile inpx(sInpxFile);
    QFile structure(structure_file);
    if(!structure.open(QFile::WriteOnly)){
        LogWarning << "Error open file:" << structure_file;
        return;
    }
    structure.write(u"AUTHOR;TITLE;SERIES;SERNO;GENRE;LIBID;FILE;FOLDER;EXT;SIZE;LANG;LIBRATE;DATE;DEL;KEYWORDS;TAG;TAGAUTHOR;TAGSERIES;\r\n"_s.toUtf8());
    structure.close();
    QFile version(version_file);
    if(!version.open(QFile::WriteOnly)){
        LogWarning << "Error open file:" << version_file;
        return;
    }
    version.write((QDate::currentDate().toString(u"dd.MM.yyyy"_s) + u"\r\n"_s).toUtf8());
    version.close();
    QFile collection(sCollectionFile);
    if(!collection.open(QFile::WriteOnly)){
        LogWarning << "Error open file:" << sCollectionFile;
        return;
    }
    const auto &lib = g::libs[idLib_];
    collection.write((
                    lib.name % u"\r\n"_s %
                    lib.name % u"_"_s % lib.sVersion % u"\r\n"_s %
                    u"65536\r\n"_s
                    u"freeLib. A local collection. Total: "_s % QString::number(lib.books.size()) % u" books.\r\n"_s
                ).toUtf8());
    collection.close();
    if(!inpx.open(QFile::WriteOnly))
    {
        LogWarning << u"Error create file:"_s + sInpxFile;
        return;
    }

    uint nCount = 0;
    auto progressStep = 99.0 / static_cast<double>(lib.books.size());
    for(const auto &book :lib.books | std::views::values){
        if(book.series.empty())
            writeInpLine(inpx, tagsName, lib, book, 0);
        else
        for(const auto &idSeries :book.series | std::views::keys){
            writeInpLine(inpx, tagsName, lib, book, idSeries);
        }
        nCount++;
        if(nCount % 1000 == 0) [[unlikely]]
            emit Progress( nCount * progressStep, nCount );
    }
    emit Progress( 99.0 , nCount );
    inpx.close();

    QFile file;
    QArchive arc(QArchive::Mode::create);
    arc.setPath(sExportDir_ % u"/"_s % BuildFileName(lib.name) % u".inpx"_s);
    arc.writeFile(sInpxFile, u"freeLib.inp"_s, QArchive::Method::BZip2, 9);
    arc.writeFile(structure_file, u"structure.info"_s);

    arc.writeFile(version_file, u"version.info"_s);

    arc.writeFile(sCollectionFile, u"collection.info"_s);
    emit Progress(100, lib.books.size());
}

void ExportThread::writeInpLine(QFile &inpx, std::unordered_map<uint, QString> &tagsName, const SLib &lib, const SBook &book, uint idSeries)
{
    QString sBookTags;
    for(auto idTag: book.idTags)
        sBookTags += tagsName[idTag] + ':';

    QString sAuthors;
    for(auto idAuthor : book.vIdAuthors){
        const SAuthor &author = lib.authors.at(idAuthor);
        sAuthors += author.sLastName % "," % author.sFirstName % ","  % author.sMiddleName % ":";
    }

    QString sAuthorTags;
    auto &firstAuthor = lib.authors.at(book.vIdAuthors.front());
    for(auto idTag :firstAuthor.idTags)
        sAuthorTags += tagsName[idTag] + u':';

    QString sSeriesTags;
    if(!book.series.empty()){
        const auto &idTags = lib.series.at(book.series.begin()->first).idTags;
        for(auto idTag :idTags){
            sSeriesTags += tagsName[idTag] + ':';
        }
    }

    QString sGenres;
    for(auto idGenre :book.vIdGenres){
        sGenres += g::genres.at(idGenre).listKeys.constFirst() + ':';
    }
    QString sIdInLib = QString::number(book.idInLib);
    QString sSize = QString::number(book.nSize);
    QString sLanguage = lib.vLanguages[book.idLanguage];
    QString sStars = QString::number(book.nStars);
    QString sDate = book.date.toString(u"yyyy-MM-dd"_s);
    QString sDeleted = book.bDeleted ?"1" :"0";
    bool bSecuence = idSeries != 0;
    QString sNumInSeries = bSecuence ?QString::number(book.series.at(idSeries)) :u""_s;
    QString sSequence = bSecuence ?lib.series.at(idSeries).sName :u""_s;
    QString sLine =
        sAuthors       % u'\4' %    //AUTHOR
        book.sName     % u'\4' %    //TITLE
        sSequence      % u'\4' %    //SERIES
        sNumInSeries   % u'\4' %    //SERNO
        sGenres        % u'\4' %    //GENRE
        sIdInLib       % u'\4' %    //LIBID
        book.sFile     % u'\4' %    //FILE
        book.sArchive  % u'\4' %    //FOLDER
        book.sFormat   % u'\4' %    //EXT
        sSize          % u'\4' %    //SIZE
        sLanguage      % u'\4' %    //LANG
        sStars         % u'\4' %    //STARS
        sDate          % u'\4' %    //DATE
        sDeleted       % u'\4' %    //DEL
        book.sKeywords % u'\4' %    //KEYWORDS
        sBookTags      % u'\4' %    //TAG
        sAuthorTags    % u'\4' %    //TAGAUTHOR
        sSeriesTags    % u"\r\n"_s; //TAGSERIES

    inpx.write(sLine.toUtf8());
}

void ExportThread::break_exp()
{
    stopped_.store(true, std::memory_order_relaxed);
}

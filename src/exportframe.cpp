#include "exportframe.h"
#include "ui_exportframe.h"

#include <QToolButton>
#include <QStringBuilder>
#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QStandardItemModel>

#include "utilites.h"

using enum BookFormat;
using enum Converter;

void enableItem(QComboBox *comboBox, int index, bool enabled)
{
    if (!comboBox || index < 0 || index >= comboBox->count())
        return;

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(comboBox->model());
    if (!model)
        return;

    QStandardItem *item = model->item(index);
    if (!item)
        return;

    Qt::ItemFlags flags = item->flags();

    if (enabled) {
        flags |= Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    } else {
        flags &= ~(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }

    item->setFlags(flags);
}

void updateCurrentItemColor(QComboBox *comboBox)
{
    if (!comboBox)
        return;

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(comboBox->model());
    if (!model)
        return;

    const int index = comboBox->currentIndex();
    if (index < 0 || index >= model->rowCount())
        return;

    QStandardItem *item = model->item(index);
    if (!item)
        return;

    const bool isDisabled = !(item->flags() & Qt::ItemIsEnabled);

    QPalette palette = comboBox->palette();

    if (isDisabled) {
        const QColor disabledColor = QApplication::palette().color(QPalette::Disabled, QPalette::Text);
        palette.setColor(QPalette::Text, disabledColor);
        palette.setColor(QPalette::ButtonText, disabledColor);
        palette.setColor(QPalette::WindowText, disabledColor);
    } else {
        palette = comboBox->style()->standardPalette();
    }

    comboBox->setPalette(palette);
}

ExportFrame::ExportFrame(QWidget *parent) :
    QFrame(parent),
    ui(new Ui::ExportFrame)
{
    ui->setupUi(this);
    ui->stackedWidget->setCurrentIndex(0);
    for(quint32 bit = 0; bit < 31u; ++bit){
        BookFormat format = static_cast<BookFormat>(quint32{1} << bit);
        for(const auto &[c, i, e] :g::conversions){
            if (!(e & BookFormats(format)))          continue;
            if (!g::converterInstalled.at(c)) continue;

            const auto it = g::stringFormat.find(format);
            if (it == g::stringFormat.cend()) continue;

            ui->OutputFormat->addItem(it->second, QVariant::fromValue(format));
            break;
        }
    }

    onConnectionTypeChanged(0);
    connect(ui->radioDevice, &QRadioButton::toggled, this, &ExportFrame::onRadioDeviceToggled);
    connect(ui->radioEmail, &QRadioButton::toggled, this, &ExportFrame::onRadioEmailToggled);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    connect(ui->OutputFormat, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this, &ExportFrame::onOutputFormatChanged);
    connect(ui->converter, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this, &ExportFrame::onConverterChanged);
#else //QT_VERSION
    connect(ui->OutputFormat, &QComboBox::currentIndexChanged, this, &ExportFrame::onOutputFormatChanged);
    connect(ui->converter, &QComboBox::currentIndexChanged, this, &ExportFrame::onConverterChanged);
#endif //QT_VERSION
    connect(ui->ConnectionType, &QComboBox::currentTextChanged, this, &ExportFrame::onConnectionTypeChanged);
#if QT_VERSION < QT_VERSION_CHECK(6, 7, 0)
    connect(ui->originalFileName, &QCheckBox::stateChanged, this, &ExportFrame::onOriginalFileNameChanged);
    connect(ui->PostprocessingCopy, &QCheckBox::stateChanged, this, &ExportFrame::onPostprocessingCopyChanged);
#ifdef USE_HTTSERVER
    connect(ui->checkBoxUseForHttp, &QCheckBox::stateChanged, this, &ExportFrame::onUseForHttpChanged);
#endif //USE_HTTSERVER
#else
    connect(ui->originalFileName, &QCheckBox::checkStateChanged, this, &ExportFrame::onOriginalFileNameChanged);
    connect(ui->PostprocessingCopy, &QCheckBox::checkStateChanged, this, &ExportFrame::onPostprocessingCopyChanged);
#ifdef USE_HTTSERVER
    connect(ui->checkBoxUseForHttp, &QCheckBox::checkStateChanged, this, &ExportFrame::onUseForHttpChanged);
#endif //USE_HTTSERVER
#endif //QT_VERSION < QT_VERSION_CHECK(6, 7, 0)

    QRegularExpression rx(u"\\b[^@\\s]+@[^@\\s]+\\.[^@\\s]+\\b"_s, QRegularExpression::CaseInsensitiveOption);
    validatorEMail.setRegularExpression(rx);

    ui->from_email->setValidator(&validatorEMail);
    ui->Email->setValidator(&validatorEMail);
    connect(ui->from_email, &QLineEdit::textChanged, this, [this](){validateEmail(this->ui->from_email);});
    connect(ui->Email, &QLineEdit::textChanged, this, [this](){validateEmail(this->ui->Email);});
}

ExportFrame::~ExportFrame()
{
    delete ui;
}

void ExportFrame::onRadioDeviceToggled(bool checked)
{
    if(checked)
        ui->stackedWidget->setCurrentIndex(0);
}

void ExportFrame::onRadioEmailToggled(bool checked)
{
    if(checked)
        ui->stackedWidget->setCurrentIndex(1);
}

void ExportFrame::onOutputFormatChanged(int /*index*/)
{
    auto format = ui->OutputFormat->currentData().value<BookFormat>();
    ui->converter->clear();
    Converters convertrs;
    for(const auto &[c, i, e] :g::conversions){
        if(e&format && g::converterInstalled.at(c)){
            convertrs |= c;
        }
    }

    for(quint32 bit = 0; bit < 31u; ++bit){
        Converter c = static_cast<Converter>(quint32{1} << bit);

        const auto &it = g::stringConverter.find(c);
        if(it == g::stringConverter.cend())
            break;
        if(convertrs & c)
            ui->converter->addItem(it->second, QVariant::fromValue(c));
    }
    updateCurrentItemColor(ui->OutputFormat);
    emit OutputFormatChanged();
}

void ExportFrame::onConverterChanged(int index)
{
    emit ConverterChanged();
}

void ExportFrame::onConnectionTypeChanged(const QString &text)
{
    if(text.toLower() == u"tcp"_s)
        ui->Port->setText(u"25"_s);
    else
        ui->Port->setText(u"465"_s);
}

void ExportFrame::Load(const ExportOptions *pExportOptions)
{
    disconnect(ui->ConnectionType, &QComboBox::currentTextChanged, this, &ExportFrame::onConnectionTypeChanged);
    ui->Email->setText(pExportOptions->sEmail);
    ui->from_email->setText(pExportOptions->sEmailFrom);
    ui->mail_subject->setText(pExportOptions->sEmailSubject);
    ui->Server->setText(pExportOptions->sEmailServer);
    ui->Port->setText(QString::number(pExportOptions->nEmailServerPort));
    ui->User->setText(pExportOptions->sEmailUser);
    ui->Password->setText(pExportOptions->sEmailPassword);
    ui->PostprocessingCopy->setChecked(pExportOptions->bPostprocessingCopy);
    ui->Path->setText(pExportOptions->sDevicePath);
    ui->originalFileName->setChecked(pExportOptions->bOriginalFileName);
    ui->ExportFileName->setText(pExportOptions->sExportFileName);
    ui->PauseMail->setValue(pExportOptions->nEmailPause);
    ui->ConnectionType->setCurrentIndex(pExportOptions->nEmailConnectionType);
    auto count = ui->OutputFormat->count();
    for(int i=0; i<count; ++i){
        if(ui->OutputFormat->itemData(i).value<BookFormat>() == pExportOptions->format){
            ui->OutputFormat->setCurrentIndex(i);
            break;
        }
    }
    count = ui->converter->count();
    for(int i=0; i<count; ++i){
        if(ui->converter->itemData(i).value<Converter>() == pExportOptions->converter){
            ui->converter->setCurrentIndex(i);
            break;
        }
    }
#ifdef USE_HTTSERVER
    ui->checkBoxUseForHttp->setChecked(pExportOptions->bUseForHttp);
#endif
    ui->askPath->setChecked(pExportOptions->bAskPath);
    ui->transliteration->setChecked(pExportOptions->bTransliteration);
    if(pExportOptions->sSendTo == u"device"_s)
        ui->radioDevice->setChecked(true);
    else
        ui->radioEmail->setChecked(true);

    UpdateToolComboBox(pExportOptions->sCurrentTool);
    connect(ui->ConnectionType, &QComboBox::currentTextChanged, this, &ExportFrame::onConnectionTypeChanged);
}

BookFormat ExportFrame::outputFormat()
{
    return ui->OutputFormat->currentData().value<BookFormat>();
}

Converter ExportFrame::converter()
{
    return ui->converter->currentData().value<Converter>();
}

bool ExportFrame::getUseForHttp()
{
    return ui->checkBoxUseForHttp->isChecked();
}

void ExportFrame::setUseForHttp(bool bUse)
{
    ui->checkBoxUseForHttp->setChecked(bUse);
}

void ExportFrame::retranslateUi()
{
    ui->retranslateUi(this);
}

void ExportFrame::Save(ExportOptions *pExportOptions)
{
    pExportOptions->sEmailFrom = ui->from_email->text().trimmed();
    pExportOptions->sEmail = ui->Email->text().trimmed();
    pExportOptions->sEmailSubject = ui->mail_subject->text().trimmed();
    pExportOptions->sEmailServer = ui->Server->text().trimmed();
    pExportOptions->nEmailServerPort = ui->Port->text().trimmed().toUInt();
    pExportOptions->sEmailUser = ui->User->text().trimmed();
    pExportOptions->sEmailPassword = ui->Password->text();
    pExportOptions->bPostprocessingCopy = ui->PostprocessingCopy->isChecked();
    pExportOptions->sDevicePath = ui->Path->text().trimmed();
    pExportOptions->nEmailPause = ui->PauseMail->value();
    pExportOptions->nEmailConnectionType = ui->ConnectionType->currentIndex();
    pExportOptions->sSendTo = ui->radioDevice->isChecked() ?u"device"_s :u"e-mail"_s;
    pExportOptions->sCurrentTool = ui->CurrentTools->currentText();
    pExportOptions->bAskPath = ui->askPath->isChecked();
    pExportOptions->bOriginalFileName = ui->originalFileName->isChecked();
    pExportOptions->sExportFileName = ui->ExportFileName->text().trimmed();
    pExportOptions->format = ui->OutputFormat->currentData().value<BookFormat>();
    auto varConverter = ui->converter->currentData();
    pExportOptions->converter = varConverter.isValid() ? varConverter.value<Converter>() :Converter::none;

#ifdef USE_HTTSERVER
    pExportOptions->bUseForHttp = ui->checkBoxUseForHttp->isChecked();
#endif
    pExportOptions->bTransliteration = ui->transliteration->isChecked();
}

void ExportFrame::UpdateToolComboBox(const QString &sCurrentTool)
{
    QString CurrentTool;
    if(sCurrentTool.isEmpty())
        CurrentTool = ui->CurrentTools->currentText();
    else
        CurrentTool = sCurrentTool;
    while(ui->CurrentTools->count()>1)
        ui->CurrentTools->removeItem(1);
    for(const auto &sToolName :g::options.tools | std::views::keys){
        ui->CurrentTools->addItem(sToolName);
        if(sToolName == CurrentTool)
        {
            ui->CurrentTools->setCurrentIndex(ui->CurrentTools->count()-1);
        }
    }
}

void ExportFrame::onUseForHttpChanged(int state)
{
    emit UseForHttpChanged(state);
}

void ExportFrame::onOriginalFileNameChanged(int state)
{
    bool bUnchecked = (state == Qt::Unchecked);
    ui->ExportFileName->setEnabled(bUnchecked);
    ui->transliteration->setEnabled(bUnchecked);
    ui->label_exportname->setEnabled(bUnchecked);
}

void ExportFrame::onPostprocessingCopyChanged(int state)
{
    bool bUnchecked = (state == Qt::Unchecked);
    ui->askPath->setEnabled(bUnchecked);
    ui->Path->setEnabled(bUnchecked);
    ui->ExportFileName->setEnabled(bUnchecked);
    ui->transliteration->setEnabled(bUnchecked);
    ui->label_path->setEnabled(bUnchecked);
    ui->label_exportname->setEnabled(bUnchecked);
    ui->originalFileName->setEnabled(bUnchecked);
}

void ExportFrame::validateEmail(QLineEdit *leEmail)
{
    if(!leEmail->hasAcceptableInput())
        leEmail->setStyleSheet(u"QLineEdit { color: red;}"_s);
    else{
        auto sColor = palette().color(QPalette::WindowText).name();
        leEmail->setStyleSheet(u"QLineEdit { color: %1;}"_s.arg(sColor));
    }
}

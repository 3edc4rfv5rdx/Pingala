#include "settingsdialog.h"

#include "alarmsound.h"
#include "appsettings.h"
#include "jsonio.h"
#include "language.h"
#include "scriptnotifier.h"
#include "syslogsender.h"
#include "toggleswitch.h"

#include <QCheckBox>
#include <QDateTime>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSysInfo>
#include <QUrl>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLocale>
#include <QTimeEdit>

namespace pingala {

SettingsDialog::SettingsDialog(const MonitorConfig &config, const AlarmConfig &alarms,
                               const ScreenSchedule &schedule, const QString &language,
                               bool confirmQuit, bool pingPaused, bool thinLinks,
                               bool showAddresses,
                               bool oneCopy, bool syslogSend, const QString &syslogServer,
                               const WebConfig &web, QWidget *parent)
    : FormDialog(parent)
    , m_config(config)
    , m_alarms(alarms)
    , m_schedule(schedule)
    , m_web(web)
    , m_language(new QComboBox)
{
    setWindowTitle(tr("Settings"));
    addPage(tr("General"));
    m_language->addItem(tr("System"), QString());
    const QStringList codes = supportedLanguages();
    for (const QString &code : codes)
        m_language->addItem(languageName(code), code);
    // One that is not known is the same as none.
    m_language->setCurrentIndex(qMax(0, m_language->findData(language)));
    addRow(tr("Language"), m_language);
    m_confirmQuit = addSwitch(tr("Confirm quitting"), confirmQuit);
    m_oneCopy = addSwitch(tr("One copy only"), oneCopy);
    m_pingPaused = addSwitch(tr("Do not ping"), pingPaused);
    m_thinLinks = addSwitch(tr("Thin links when up"), thinLinks);
    m_showAddresses = addSwitch(tr("Show IP addresses"), showAddresses);
    addPage(tr("Ping"));

    const MonitorConfig usual;
    m_interval =
        addNumber(tr("Interval, s"), config.intervalMs, usual.intervalMs, MS_PER_SECOND);
    m_timeout = addNumber(tr("Timeout, s"), config.timeoutMs, usual.timeoutMs, MS_PER_SECOND);
    m_downAfter = addNumber(downAfterLabel(), config.downAfter, usual.downAfter);
    m_upAfter = addNumber(tr("Up after answers"), config.upAfter, usual.upAfter);
    m_loss = addNumber(lossLabel(), config.lossPercent, usual.lossPercent);
    m_slow = addNumber(slowLabel(), config.slowMs, usual.slowMs);
    m_recover = addNumber(tr("Good again after, s"), config.recoverMs / MS_PER_SECOND,
                          usual.recoverMs / MS_PER_SECOND);
    m_grace = addNumber(tr("Grace after outage, s"), config.graceMs / MS_PER_SECOND,
                        usual.graceMs / MS_PER_SECOND);
    addPage(tr("Alarms"));
    m_repeat = addNumber(tr("Repeat alarm, s"), alarms.repeatSeconds,
                         AlarmConfig().repeatSeconds);
    m_flash = addSwitch(tr("Flash background"), alarms.flash);
    addSound();
    addSchedule();
    addWeb();
    addFiles();
    // Both stand on the page of the files, under them.
    addScript();
    addSyslog(syslogSend, syslogServer);
    m_language->setFocus();
}

void SettingsDialog::addSound()
{
    QWidget *row = new QWidget;
    QHBoxLayout *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    m_sound = new ToggleSwitch;
    m_sound->setChecked(m_alarms.sound);
    m_sound->setAccessibleName(tr("Sound"));
    rowLayout->addWidget(m_sound);
    m_volume = new QSlider(Qt::Horizontal);
    m_volume->setRange(VOLUME_PERCENT_RANGE.least, VOLUME_PERCENT_RANGE.most);
    m_volume->setValue(m_alarms.volumePercent);
    m_volume->setAccessibleName(tr("Volume"));
    m_volume->setToolTip(tr("Volume"));
    rowLayout->addWidget(m_volume, 1);
    row->setFocusProxy(m_sound);
    addRow(tr("Sound"), row);

    m_soundDevice = new QComboBox;
    const QList<SoundOutput> outputs = AlarmSound::outputs(m_alarms.soundDevice);
    for (const SoundOutput &output : outputs)
        m_soundDevice->addItem(output.name, output.id);
    m_soundDevice->setCurrentIndex(m_soundDevice->findData(m_alarms.soundDevice));
    addRow(tr("Sound output"), m_soundDevice);

    m_fallSound = addSoundFile(tr("Down sound"), &AlarmConfig::fallOn, m_alarms.fallSound,
                               m_fallOn);
    m_riseSound = addSoundFile(tr("Up sound"), &AlarmConfig::riseOn, m_alarms.riseSound,
                               m_riseOn);
    m_warningSound = addSoundFile(tr("Warning sound"), &AlarmConfig::warningOn,
                                  m_alarms.warningSound, m_warningOn);
}

QLineEdit *SettingsDialog::addSoundFile(const QString &label, bool AlarmConfig::*sound,
                                        const QString &path, QCheckBox *&toggle)
{
    QWidget *row = new QWidget;
    QHBoxLayout *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    toggle = new ToggleSwitch;
    toggle->setChecked(m_alarms.*sound);
    toggle->setAccessibleName(label);
    rowLayout->addWidget(toggle);
    QLineEdit *field = new QLineEdit(path);
    field->setAccessibleName(label);
    field->setPlaceholderText(tr("Built-in"));
    rowLayout->addWidget(field, 1);
    QPushButton *test = new QPushButton(tr("Test"));
    test->setAutoDefault(false); // Enter stays with OK
    connect(test, &QPushButton::clicked, this, [this, row, sound] { testSound(row, sound); });
    rowLayout->addWidget(test);
    row->setFocusProxy(field);
    addRow(label, row);
    return field;
}

void SettingsDialog::readSound(AlarmConfig &config) const
{
    config.sound = m_sound->isChecked();
    config.volumePercent = m_volume->value();
    config.soundDevice = m_soundDevice->currentData().toString();
    config.fallOn = m_fallOn->isChecked();
    config.riseOn = m_riseOn->isChecked();
    config.warningOn = m_warningOn->isChecked();
    config.fallSound = m_fallSound->text().trimmed();
    config.riseSound = m_riseSound->text().trimmed();
    config.warningSound = m_warningSound->text().trimmed();
}

void SettingsDialog::testSound(QWidget *row, bool AlarmConfig::*sound)
{
    for (const QLineEdit *field : {m_fallSound, m_riseSound, m_warningSound})
        clearRefusal(field->parentWidget());
    AlarmConfig config;
    readSound(config);
    // Asked for, even while alarms are not heard.
    config.sound = true;
    // That one alone: what is wrong with the others is not told.
    config.fallOn = config.riseOn = config.warningOn = false;
    config.*sound = true;
    // A new one each time, for what is wrong to be told again.
    delete m_preview;
    m_preview = new AlarmSound(this);
    connect(m_preview, &AlarmSound::errorChanged, this, [this, row] {
        if (!m_preview->error().isEmpty())
            refuse(row, m_preview->error());
    });
    m_preview->setConfig(config);
    if (sound == &AlarmConfig::warningOn)
        m_preview->playWarning();
    else
        m_preview->play(sound == &AlarmConfig::riseOn ? AlarmEvent::Rise : AlarmEvent::Fall);
}

void SettingsDialog::addSchedule()
{
    addPage(tr("Schedule"));
    m_alwaysWork = addSwitch(tr("Work round the clock"), m_schedule.alwaysWork);
    m_screensaver = addSwitch(tr("Screensaver"), m_schedule.screensaver);
    m_keepScreenOn = addSwitch(tr("Keep the screen on in full screen"), m_schedule.keepScreenOn);

    QWidget *days = new QWidget;
    QHBoxLayout *daysLayout = new QHBoxLayout(days);
    daysLayout->setContentsMargins(0, 0, 0, 0);
    const QLocale locale(currentLanguage());
    for (int day = Qt::Monday; day <= Qt::Sunday; ++day) {
        QCheckBox *box = new QCheckBox(locale.standaloneDayName(day, QLocale::ShortFormat));
        box->setChecked(m_schedule.workDays.contains(day));
        daysLayout->addWidget(box);
        m_workDays.append(box);
    }
    addRow(tr("Work days"), days);

    m_workHours = new QWidget;
    QHBoxLayout *hoursLayout = new QHBoxLayout(m_workHours);
    hoursLayout->setContentsMargins(0, 0, 0, 0);
    m_from = new QTimeEdit(m_schedule.from);
    m_to = new QTimeEdit(m_schedule.to);
    for (QTimeEdit *edit : {m_from, m_to}) {
        edit->setDisplayFormat(QStringLiteral("HH:mm"));
        hoursLayout->addWidget(edit);
    }
    m_workHours->setFocusProxy(m_from);
    addRow(tr("Work hours"), m_workHours);

    m_idle = addNumber(tr("Screensaver after, min"), m_schedule.idleMinutes,
                       ScreenSchedule().idleMinutes);

    m_onlyRoundTheClock = addSwitch(tr("Only Always nodes at night"),
                                    m_schedule.onlyRoundTheClock);
    m_notifyAtWork = addSwitch(tr("Notify in work hours too"), m_schedule.notifyAtWork);
}

bool SettingsDialog::syslogSend() const
{
    return m_syslogSend->isChecked();
}

QString SettingsDialog::syslogServer() const
{
    return m_syslogServer->text().trimmed();
}

QString SettingsDialog::problemOf(const QWidget *field) const
{
    if (!m_syslogServer || field != m_syslogServer->parentWidget() || syslogServer().isEmpty()
        || parseSyslogServer(syslogServer()))
        return QString();
    return wrongAddress();
}

QPushButton *SettingsDialog::addTested(const QString &label, QLineEdit *field,
                                       const std::function<void()> &forget, QWidget *before)
{
    QWidget *row = new QWidget;
    QHBoxLayout *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    if (before)
        rowLayout->addWidget(before);
    rowLayout->addWidget(field, 1);
    QPushButton *button = new QPushButton(tr("Test"));
    button->setAutoDefault(false); // Enter stays with OK
    rowLayout->addWidget(button);
    row->setFocusProxy(field);
    // Another text has not been tried; nor is there one to try in an empty field.
    const auto untried = [field, button, forget] {
        forget();
        button->setText(tr("Test"));
        button->setEnabled(!field->text().trimmed().isEmpty());
    };
    connect(field, &QLineEdit::textChanged, this, untried);
    untried();
    addRow(label, row);
    return button;
}

void SettingsDialog::showSending(QPushButton *button)
{
    button->setText(tr("Sending"));
    button->setEnabled(false);
}

void SettingsDialog::showSent(QPushButton *button, QWidget *row, const QString &error)
{
    button->setText(error.isEmpty() ? tr("Sent") : tr("Test"));
    button->setEnabled(true);
    if (!error.isEmpty())
        refuse(row, error);
}

void SettingsDialog::addScript()
{
    m_notifyScript = new QLineEdit(m_schedule.notifyScript);
    m_testScript = addTested(tr("Notification script"), m_notifyScript, [this] {
        delete m_notifier;
        m_notifier = nullptr;
    });
    connect(m_testScript, &QPushButton::clicked, this, &SettingsDialog::testScript);
}

void SettingsDialog::testScript()
{
    QWidget *row = m_notifyScript->parentWidget();
    clearRefusal(row);
    delete m_notifier;
    m_notifier = new ScriptNotifier(ScriptNotifier::GATHER_MS, this);
    m_notifier->setScript(m_notifyScript->text().trimmed());
    connect(m_notifier, &ScriptNotifier::finished, this,
            [this, row] { showSent(m_testScript, row, m_notifier->error()); });
    // Before the start: one that cannot be run says so at once.
    showSending(m_testScript);
    m_notifier->sendTest();
}

void SettingsDialog::addSyslog(bool send, const QString &server)
{
    const QString label = tr("Send to syslog server");
    m_syslogSend = new ToggleSwitch;
    m_syslogSend->setChecked(send);
    m_syslogSend->setAccessibleName(label);
    m_syslogServer = new QLineEdit(server);
    m_testSyslog = addTested(
        label, m_syslogServer,
        [this] {
            delete m_syslogTry;
            m_syslogTry = nullptr;
        },
        m_syslogSend);
    connect(m_testSyslog, &QPushButton::clicked, this, &SettingsDialog::testSyslog);
    checkField(m_syslogServer->parentWidget());
}

void SettingsDialog::testSyslog()
{
    QWidget *row = m_syslogServer->parentWidget();
    clearRefusal(row);
    const QString problem = problemOf(row);
    if (!problem.isEmpty()) {
        refuse(row, problem);
        return;
    }
    delete m_syslogTry;
    m_syslogTry = new SyslogSender(this);
    connect(m_syslogTry, &SyslogSender::finished, this,
            [this, row] { showSent(m_testSyslog, row, m_syslogTry->error()); });
    // Before the sending: to an address the message leaves at once.
    showSending(m_testSyslog);
    m_syslogTry->setServer(syslogServer());
    m_syslogTry->send(syslogTestMessage(QDateTime::currentDateTime(), QSysInfo::machineHostName()));
}

void SettingsDialog::addWeb()
{
    addPage(tr("Web"));
    m_webOn = addSwitch(tr("Web page"), m_web.on);
    m_webPort = addNumber(tr("Port"), m_web.port, WebConfig().port);
    m_webPassword = new QLineEdit(m_web.password);
    m_webPassword->setEchoMode(QLineEdit::Password);
    addRow(tr("Password"), m_webPassword);
}

void SettingsDialog::addFiles()
{
    addPage(tr("Files"));
    const auto addPath = [this](const QString &label, const QString &path) {
        QLabel *text = new QLabel(QDir::toNativeSeparators(path));
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        addRow(label, text);
    };
    addPath(tr("Settings"), AppSettings::settingsFile());
    addPath(tr("Maps"), AppSettings::mapsFolder());
    addPath(tr("History"), AppSettings::historyFolder());
    QPushButton *open = new QPushButton(tr("Open folder"));
    connect(open, &QPushButton::clicked, this, [this, open] {
        const QString folder = AppSettings::dataFolder();
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folder)))
            refuse(open, withPlace(QDir::toNativeSeparators(folder), tr("cannot be opened")));
    });
    addRow(QString(), open);
}

QString SettingsDialog::language() const
{
    return m_language->currentData().toString();
}

bool SettingsDialog::oneCopy() const
{
    return m_oneCopy->isChecked();
}

bool SettingsDialog::confirmQuit() const
{
    return m_confirmQuit->isChecked();
}

bool SettingsDialog::pingPaused() const
{
    return m_pingPaused->isChecked();
}

bool SettingsDialog::showAddresses() const
{
    return m_showAddresses->isChecked();
}

bool SettingsDialog::thinLinks() const
{
    return m_thinLinks->isChecked();
}

void SettingsDialog::accept()
{
    const MonitorConfig usual;
    MonitorConfig config;
    int recoverSeconds = 0;
    int graceSeconds = 0;
    AlarmConfig alarms;
    ScreenSchedule schedule;
    if (!readNumber(m_interval, INTERVAL_MS_RANGE, usual.intervalMs, config.intervalMs,
                    MS_PER_SECOND))
        return;
    // An answer is not waited for longer than until the next request.
    const Range timeoutRange{TIMEOUT_MS_RANGE.least, config.intervalMs};
    if (!readNumber(m_timeout, timeoutRange, qMin(usual.timeoutMs, config.intervalMs),
                    config.timeoutMs, MS_PER_SECOND)
        || !readNumber(m_downAfter, DOWN_AFTER_RANGE, usual.downAfter, config.downAfter)
        || !readNumber(m_upAfter, UP_AFTER_RANGE, usual.upAfter, config.upAfter)
        || !readNumber(m_loss, LOSS_PERCENT_RANGE, usual.lossPercent, config.lossPercent)
        || !readNumber(m_slow, SLOW_MS_RANGE, usual.slowMs, config.slowMs)
        || !readNumber(m_recover, SECONDS_RANGE, usual.recoverMs / MS_PER_SECOND,
                       recoverSeconds)
        || !readNumber(m_grace, SECONDS_RANGE, usual.graceMs / MS_PER_SECOND, graceSeconds)
        || !readNumber(m_repeat, REPEAT_SECONDS_RANGE, alarms.repeatSeconds,
                       alarms.repeatSeconds)
        || !readNumber(m_idle, IDLE_MINUTES_RANGE, schedule.idleMinutes, schedule.idleMinutes))
        return;
    WebConfig web;
    if (!readNumber(m_webPort, WEB_PORT_RANGE, web.port, web.port))
        return;
    web.on = m_webOn->isChecked();
    web.password = m_webPassword->text();
    const QString problem = problemOf(m_syslogServer->parentWidget());
    if (!problem.isEmpty()) {
        refuse(m_syslogServer->parentWidget(), problem);
        return;
    }
    schedule.from = m_from->time();
    schedule.to = m_to->time();
    if (schedule.from >= schedule.to) {
        refuse(m_workHours, tr("the end is not after the start"));
        return;
    }
    schedule.alwaysWork = m_alwaysWork->isChecked();
    schedule.screensaver = m_screensaver->isChecked();
    schedule.keepScreenOn = m_keepScreenOn->isChecked();
    schedule.onlyRoundTheClock = m_onlyRoundTheClock->isChecked();
    schedule.notifyScript = m_notifyScript->text().trimmed();
    schedule.notifyAtWork = m_notifyAtWork->isChecked();
    schedule.workDays.clear();
    for (int i = 0; i < m_workDays.size(); ++i) {
        if (m_workDays.at(i)->isChecked())
            schedule.workDays.insert(Qt::Monday + i);
    }
    m_schedule = schedule;
    config.recoverMs = recoverSeconds * MS_PER_SECOND;
    config.graceMs = graceSeconds * MS_PER_SECOND;
    m_config = config;
    alarms.flash = m_flash->isChecked();
    readSound(alarms);
    m_alarms = alarms;
    m_web = web;
    FormDialog::accept();
}

} // namespace pingala

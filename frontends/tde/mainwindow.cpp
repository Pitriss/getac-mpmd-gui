#include "mainwindow.h"

#include <tqcombobox.h>
#include <tqgrid.h>
#include <tqlayout.h>
#include <tqlabel.h>
#include <tqtimer.h>
#include <tqpushbutton.h>
#include <tqwidget.h>

using namespace mpmd_gui;

MainWindow::MainWindow()
    : TQMainWindow(0, "getac-mpmd-tde")
{
    setCaption("Getac MPMD");
    setMinimumSize(320, 190);

    TQWidget* central = new TQWidget(this);
    TQGridLayout* layout = new TQGridLayout(central, 6, 2, 8);

    connection_ = new TQLabel("Connecting...", central);
    posture_ = new TQLabel("-", central);
    orientation_ = new TQLabel("-", central);
    modifier_ = new TQLabel("-", central);
    mode_ = new TQComboBox(central);
    mode_->insertItem("Automatic");
    mode_->insertItem("Manual");
    mode_->insertItem("Hold to rotate");

    layout->addWidget(new TQLabel("Daemon:", central), 0, 0);
    layout->addWidget(connection_, 0, 1);
    layout->addWidget(new TQLabel("Posture:", central), 1, 0);
    layout->addWidget(posture_, 1, 1);
    layout->addWidget(new TQLabel("Orientation:", central), 2, 0);
    layout->addWidget(orientation_, 2, 1);
    layout->addWidget(new TQLabel("Modifier:", central), 3, 0);
    layout->addWidget(modifier_, 3, 1);
    layout->addWidget(new TQLabel("Rotation mode:", central), 4, 0);
    layout->addWidget(mode_, 4, 1);

    TQPushButton* refreshButton = new TQPushButton("Refresh", central);
    layout->addMultiCellWidget(refreshButton, 5, 5, 0, 1);

    setCentralWidget(central);

    connect(mode_, TQ_SIGNAL(activated(int)),
            this, TQ_SLOT(modeChanged(int)));
    connect(refreshButton, TQ_SIGNAL(clicked()),
            this, TQ_SLOT(refresh()));

    timer_ = new TQTimer(this);
    connect(timer_, TQ_SIGNAL(timeout()), this, TQ_SLOT(refresh()));
    timer_->start(1500);

    refresh();
}

void MainWindow::refresh()
{
    const StatusResult result = client_.status();

    if (!result.ok) {
        connection_->setText(
            TQString("Disconnected: ") +
            TQString::fromLocal8Bit(result.error.c_str()));
        posture_->setText("-");
        orientation_->setText("-");
        modifier_->setText("-");
        mode_->setEnabled(false);
        return;
    }

    const DaemonStatus& status = result.status;
    connection_->setText("Connected");
    posture_->setText(TQString::fromLocal8Bit(status.posture.c_str()));
    orientation_->setText(TQString::fromLocal8Bit(status.orientation.c_str()));
    modifier_->setText(status.modifier_held ? "Held" : "Released");
    mode_->setEnabled(true);

    mode_->blockSignals(true);
    mode_->setCurrentItem(static_cast<int>(status.mode));
    mode_->blockSignals(false);
}

void MainWindow::modeChanged(int index)
{
    if (index < 0 || index > 2)
        return;

    const RotationMode requested = static_cast<RotationMode>(index);
    const DaemonResult result = client_.set_mode(requested);

    refresh();

    if (!result.ok) {
        connection_->setText(
            TQString("Mode change failed: ") +
            TQString::fromLocal8Bit(result.error.c_str()));
    }
}

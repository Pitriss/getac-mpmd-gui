#ifndef MPMD_TDE_MAINWINDOW_H
#define MPMD_TDE_MAINWINDOW_H

#include "mpmd_gui/daemon_client.hpp"

#include <tqmainwindow.h>

class TQComboBox;
class TQLabel;
class TQTimer;

class MainWindow : public TQMainWindow
{
    TQ_OBJECT

public:
    MainWindow();

public slots:
    void refresh();
    void modeChanged(int index);

private:
    mpmd_gui::DaemonClient client_;
    TQLabel* connection_;
    TQLabel* posture_;
    TQLabel* orientation_;
    TQLabel* modifier_;
    TQComboBox* mode_;
    TQTimer* timer_;
};

#endif

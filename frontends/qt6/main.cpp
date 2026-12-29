#include "mpmd_gui/daemon_client.hpp"

#include <QApplication>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QMainWindow>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

using namespace mpmd_gui;

class MainWindow final : public QMainWindow {
public:
    MainWindow()
    {
        setWindowTitle("Getac MPMD");
        setMinimumWidth(320);

        auto* central = new QWidget(this);
        auto* layout = new QVBoxLayout(central);
        auto* form = new QFormLayout;

        connection_ = new QLabel("Connecting...", central);
        posture_ = new QLabel("-", central);
        orientation_ = new QLabel("-", central);
        modifier_ = new QLabel("-", central);
        mode_ = new QComboBox(central);

        mode_->addItem("Automatic", "automatic");
        mode_->addItem("Manual", "manual");
        mode_->addItem("Hold to rotate", "hold_to_rotate");

        form->addRow("Daemon:", connection_);
        form->addRow("Posture:", posture_);
        form->addRow("Orientation:", orientation_);
        form->addRow("Modifier:", modifier_);
        form->addRow("Rotation mode:", mode_);

        layout->addLayout(form);
        setCentralWidget(central);

        connect(mode_, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this](int index) {
            if (index < 0) return;

            const QString selected = mode_->itemData(index).toString();
            RotationMode requested;

            if (selected == "automatic")
                requested = RotationMode::automatic;
            else if (selected == "manual")
                requested = RotationMode::manual;
            else
                requested = RotationMode::hold_to_rotate;

            const auto result = client_.set_mode(requested);
            if (!result.ok) {
                connection_->setText(
                    QString("Mode change failed: %1")
                        .arg(QString::fromStdString(result.error)));
            }
            refresh();
        });

        timer_ = new QTimer(this);
        connect(timer_, &QTimer::timeout, this, [this] { refresh(); });
        timer_->start(1500);

        refresh();
    }

private:
    void refresh()
    {
        const auto result = client_.status();

        if (!result.ok) {
            connection_->setText(
                QString("Disconnected: %1")
                    .arg(QString::fromStdString(result.error)));
            posture_->setText("-");
            orientation_->setText("-");
            modifier_->setText("-");
            mode_->setEnabled(false);
            return;
        }

        const auto& status = result.status;
        connection_->setText("Connected");
        posture_->setText(QString::fromStdString(status.posture));
        orientation_->setText(QString::fromStdString(status.orientation));
        modifier_->setText(status.modifier_held ? "Held" : "Released");
        mode_->setEnabled(true);

        const QSignalBlocker blocker(mode_);
        const QString current = QString::fromLatin1(to_string(status.mode));
        const int index = mode_->findData(current);
        if (index >= 0)
            mode_->setCurrentIndex(index);
    }

    DaemonClient client_;
    QLabel* connection_{};
    QLabel* posture_{};
    QLabel* orientation_{};
    QLabel* modifier_{};
    QComboBox* mode_{};
    QTimer* timer_{};
};

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    MainWindow window;
    window.show();
    return app.exec();
}

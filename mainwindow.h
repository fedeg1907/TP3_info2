#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTcpSocket>
#include <stdint.h>
#include <QTimer>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

public slots:
    void connect_to_server();
    void socket_connected();
    void connection_lost();
    void enviar_reg();
    void data_ready();
    void limpiar_graf();
    void prep_curvas(int cant_registros);
    void request();
    void cargar_inter();

private:
    Ui::MainWindow *ui;
    QTcpSocket socket;
    uint16_t CRC(uint8_t *data, uint16_t len);
    QVector<double> x_datos;
    QVector<QVector<double>> y_datos;
    int cont_muestras = 0;
    QTimer timer;

};
#endif // MAINWINDOW_H

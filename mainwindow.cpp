#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "muParser.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    ui->btn_connect->setStyleSheet("background-color: red");
    ui->update_pb->setEnabled(false);
    ui->request_pb->setEnabled(false);
    cargar_inter();

    ui->plot->legend->setVisible(true);
    ui->plot->replot();

    connect(ui->btn_connect, &QPushButton::clicked, this, &MainWindow::connect_to_server);
    connect(&socket, &QTcpSocket::connected, this, &MainWindow::socket_connected);
    connect(&socket, &QTcpSocket::disconnected, this, &MainWindow::connection_lost);
    connect(ui->update_pb, &QPushButton::clicked, this, &MainWindow::enviar_reg);
    connect(&socket, &QTcpSocket::readyRead, this, &MainWindow::data_ready);
    connect(ui->clear_pb, &QPushButton::clicked, this, &MainWindow::limpiar_graf);
    connect(&timer, &QTimer::timeout, this, &MainWindow::enviar_reg);
    connect(ui->request_pb, &QPushButton::clicked, this, &MainWindow::request);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::connect_to_server(){
    if(!socket.isOpen()){
        QString ip = ui->ip_le->text();
        QString port = ui->port_le->text();
        socket.connectToHost(ip,port.toInt());
        ui->btn_connect->setText("DISCONNECT");
        ui->btn_connect->setStyleSheet("background-color: green");
    }else{
        socket.disconnectFromHost();
        ui->btn_connect->setText("CONNECT");
        ui->btn_connect->setStyleSheet("background-color: red");
    }
}

void MainWindow::socket_connected(){
    qDebug() << "el servidor acepto la conexion";
    ui->update_pb->setEnabled(true);
    ui->request_pb->setEnabled(true);
}

void MainWindow::connection_lost(){
    qDebug() << "conexion perdida";
    ui->update_pb->setEnabled(false);
    ui->request_pb->setEnabled(false);
    timer.stop();
}

uint16_t MainWindow::CRC(uint8_t *data, uint16_t len){
    //123456789 -> 0xBB3D
    uint16_t i, j, temp_bit, temp_int, crc;
    crc = 0xFFFF;
    for ( i = 0; i < len; i++ ){
        temp_int = *data++;
        crc ^= temp_int;
        for ( j = 0; j < 8; j++ ){
            temp_bit = crc & 0x0001;
            crc >>= 1;
            if ( temp_bit != 0 ){
                crc ^= 0xA001;
            }
        }
    }
    return crc;
}

uint8_t get_msb(uint16_t data){
    uint8_t msb = data >> 8;
    return msb;
}

uint8_t get_lsb(uint16_t data){
    uint8_t lsb = data & 0xFF;
    return lsb;
}

void MainWindow::enviar_reg(){
    uint8_t frame[8];

    frame[0] = ui->address->text().toInt();
    frame[1] = 3;

    uint8_t st_add_h = get_msb(ui->start_address->text().toInt());
    uint8_t st_add_l = get_lsb(ui->start_address->text().toInt());
    frame[2] = st_add_h;
    frame[3] = st_add_l;

    uint8_t nor_h = get_msb(ui->reg_count->text().toInt());
    uint8_t nor_l = get_lsb(ui->reg_count->text().toInt());
    frame[4] = nor_h;
    frame[5] = nor_l;

    uint16_t crc_value = CRC(frame,6);
    uint8_t crc_lsb = get_lsb(crc_value);
    uint8_t crc_msb = get_msb(crc_value);
    frame[6] = crc_lsb;
    frame[7] = crc_msb;

    if(socket.isOpen()){
        QString frame_hex = "";
        for(int i=0 ; i<8 ; i++){
            frame_hex.append("0x");
            if(frame[i] < 0x10){
                frame_hex.append("0");
            }
            frame_hex.append(QString::number(frame[i],16));
            frame_hex.append(" ");
        }
        qDebug() << "frame: " << frame_hex;
        socket.write((char*)frame,8);
    }
}

void MainWindow::data_ready(){
    QByteArray mb_response = socket.readAll();
    QString hex_response = mb_response.toHex(' ');
    qDebug() << "response: " << hex_response;

    if(mb_response.size() < 5){ // minimo necesario
        return;
    }

    uint8_t func_code = mb_response[1];
    uint8_t cant_bytes = mb_response[2];

    if(func_code != 0x03){
        return;
    }

    int tot_bytes = 3 + cant_bytes + 2; //3 bytes iniciales + cant_bytes + 2 de crc
    if(mb_response.size() < tot_bytes){
        return;
    }

    int cant_reg = cant_bytes / 2;
    qDebug() << "registros recibidos: " << cant_reg;
    prep_curvas(cant_reg);
    x_datos.append(cont_muestras);
    cont_muestras = cont_muestras + 1;

    int max_puntos = ui->points_le->text().toInt(); // limito cant de puntos
    int sobr = 0;
    if(max_puntos > 0 && x_datos.size() > max_puntos){
        sobr = x_datos.size() - max_puntos;
        x_datos.remove(0,sobr);
    }

    for(int i=0 ; i<cant_reg ; i++){ // extraigo registro y lo sumo a su curva
        uint8_t high = mb_response[3 + i * 2];
        uint8_t low = mb_response[3 + i * 2 + 1];
        uint16_t valor = (high << 8) | low;
        y_datos[i].append(valor);

        if(sobr > 0 && y_datos[i].size() > max_puntos){
            y_datos[i].remove(0 , y_datos[i].size() - max_puntos);
        }
        ui->plot->graph(i)->setData(x_datos,y_datos[i]);
    }
    //ajusto ejes y redibujo
    ui->plot->rescaleAxes();
    ui->plot->replot();
}

void MainWindow::prep_curvas(int cant_registros){
    if(ui->plot->graphCount() == cant_registros && ui->plot->graphCount() > 0){
        return;
    }
    ui->plot->clearGraphs();
    x_datos.clear();
    y_datos.clear();
    cont_muestras = 0;

    QColor colores[12] = {
        Qt::blue,        // curva 1
        Qt::red,         // curva 2
        Qt::green,       // curva 3
        Qt::yellow,      // curva 4
        Qt::black,       // curva 5
        Qt::magenta,     // curva 6
        Qt::darkBlue,    // curva 7
        Qt::darkRed,     // curva 8
        Qt::darkGreen,   // curva 9
        Qt::darkYellow,  // curva 10
        Qt::darkMagenta, // curva 11
        Qt::darkGray     // curva 12
    };

    for(int i=0 ; i<cant_registros ; i++){
        ui->plot->addGraph();
        ui->plot->graph(i)->setName(QString("Dato %1").arg(i+1));
        if(i < 12){
            QPen lapiz(colores[i]);
            ui->plot->graph(i)->setPen(lapiz);
        }
        y_datos.append(QVector<double>());
    }

    ui->plot->legend->setVisible(true);
}

void MainWindow::limpiar_graf(){
    x_datos.clear();
    y_datos.clear();
    cont_muestras = 0;

    ui->plot->clearGraphs();
    ui->plot->legend->setVisible(true);
    ui->plot->replot();
}

void MainWindow::cargar_inter(){
    ui->request_cb->clear();
    ui->request_cb->addItem("Manual",0);
    ui->request_cb->addItem("0.5 s",500);
    ui->request_cb->addItem("1 s",1000);
    ui->request_cb->addItem("2 s",2000);
    ui->request_cb->addItem("5 s",5000);
}

void MainWindow::request(){
    if(!socket.isOpen()){
        timer.stop();
        return;
    }
    int inter = ui->request_cb->currentData().toInt();
    if(inter > 0){
        timer.setInterval(inter);
        timer.start();
    }else{
        timer.stop();
    }
    enviar_reg();
}
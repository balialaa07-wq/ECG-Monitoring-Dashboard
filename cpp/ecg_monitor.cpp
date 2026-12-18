#define _USE_MATH_DEFINES
#include <QApplication>
#include <QWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QCloseEvent>
#include <QCommandLineParser>
#include <QSerialPort>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QtCharts/QLegend>
#include <QPainter>
#include <QDebug>
#include <deque>
#include <random>
#include <cmath>
#include <algorithm>


constexpr int FS=200, WINDOW_SEC=5, N_WIN=FS*WINDOW_SEC;
constexpr int WIPER_SAMPLES=int(0.05*N_WIN);
constexpr double POWER_LINE_HZ=50.0;
constexpr int BPM_BRADY=50, BPM_TACHY=120;
const QColor BG("#000000"), GRID("#143c14"), TRACE("#00FF00"),
             BPM_COLOR("#00FF66"), WARN("#FFB000"),
             DIAG("#00E5FF"), DANGER("#FF3030");

struct Sample { int raw=512, leadsOff=0, beat=0, bpm=0; };

class Biquad {
public:
    double b0=1,b1=0,b2=0,a1=0,a2=0,x1=0,x2=0,y1=0,y2=0;
    double run(double x) {
        double y=b0*x+b1*x1+b2*x2-a1*y1-a2*y2;
        x2=x1; x1=x; y2=y1; y1=y; return y;
    }
    static Biquad hp(double fs,double fc,double q) {
        double w=2*M_PI*fc/fs,c=cos(w),s=sin(w),a=s/(2*q),a0=1+a;
        Biquad f; f.b0=(1+c)*.5/a0; f.b1=-(1+c)/a0; f.b2=f.b0;
        f.a1=-2*c/a0; f.a2=(1-a)/a0; return f;
    }
    static Biquad lp(double fs,double fc,double q) {
        double w=2*M_PI*fc/fs,c=cos(w),s=sin(w),a=s/(2*q),a0=1+a;
        Biquad f; f.b0=(1-c)*.5/a0; f.b1=(1-c)/a0; f.b2=f.b0;
        f.a1=-2*c/a0; f.a2=(1-a)/a0; return f;
    }
    static Biquad notch(double fs,double fc,double q) {
        double w=2*M_PI*fc/fs,c=cos(w),s=sin(w),a=s/(2*q),a0=1+a;
        Biquad f; f.b0=1/a0; f.b1=-2*c/a0; f.b2=f.b0;
        f.a1=-2*c/a0; f.a2=(1-a)/a0; return f;
    }
};

class ECGFilter {
    Biquad high=Biquad::hp(FS,.5,std::sqrt(.5));
    Biquad low1=Biquad::lp(FS,40,.541196100146197);
    Biquad low2=Biquad::lp(FS,40,1.306562964876377);
    Biquad mains=Biquad::notch(FS,POWER_LINE_HZ,30);
public:
    double process(double x) {
        return mains.run(low2.run(low1.run(high.run(x))));
    }
};

class BeatDetector {
    double mu=0,var=.02,alpha=1.0/(.6*FS),K=3.5;
    qint64 lastPeak=-1;
    bool armed=true;
public:
    int bpm=0;
    bool update(double sample,qint64 nowMs) {
        double now=nowMs/1000.0,d=sample-mu;
        mu+=alpha*d; var+=alpha*(d*d-var);
        double sd=std::max(std::sqrt(std::max(var,0.0)),1e-4);
        double threshold=mu+K*sd;
        bool beat=false;
        if(armed && sample>threshold) {
            if(lastPeak<0 || now-lastPeak/1000.0>.28) {
                if(lastPeak>=0) {
                    double rr=now-lastPeak/1000.0;
                    if(rr>.25 && rr<3.0) {
                        double instant=60.0/rr;
                        bpm=bpm==0?int(std::lround(instant)):
                            int(std::lround(.6*bpm+.4*instant));
                    }
                }
                lastPeak=nowMs; armed=false; beat=true;
            }
        }
        if(sample<mu+.5*sd) armed=true;
        return beat;
    }
};

class MonitorWindow : public QWidget {
public:
    explicit MonitorWindow() {
        buffer.fill(qQNaN(),N_WIN);
        buildUi();
        elapsed.start();
        connect(&guiTimer,&QTimer::timeout,this,&MonitorWindow::tick);
        guiTimer.start(16);
    }
    bool openSerial(const QString& port,int baud) {
        serial.setPortName(port); serial.setBaudRate(baud);
        if(!serial.open(QIODevice::ReadOnly)) {
            QMessageBox::critical(this,"Serial error",
                "Cannot open "+port+":\n"+serial.errorString());
            return false;
        }
        connect(&serial,&QSerialPort::readyRead,this,&MonitorWindow::readSerial);
        return true;
    }
    void enableSimulation() { simulation=true; }

protected:
    void closeEvent(QCloseEvent* e) override {
        if(serial.isOpen()) serial.close();
        e->accept();
    }

private:
    void buildUi() {
        setWindowTitle("ECG Patient Monitor (fast)");
        setStyleSheet("QWidget{background:#000000;color:#00FF66;}");
        resize(1200,640);
        auto* root=new QHBoxLayout(this);
        root->setContentsMargins(6,6,6,6); root->setSpacing(8);

        chart=new QChart(); chart->legend()->hide();
        chart->setBackgroundBrush(BG); chart->setPlotAreaBackgroundBrush(BG);
        chart->setPlotAreaBackgroundVisible(true);
        // Grid drawn by the axes themselves (replaces 41 extra chart series)
        xAxis=new QValueAxis(); xAxis->setRange(0,WINDOW_SEC);
        xAxis->setTickCount(WINDOW_SEC+1); xAxis->setMinorTickCount(4);
        yAxis=new QValueAxis(); yAxis->setRange(-1.2,1.6); yAxis->setTickCount(15);
        for(auto* ax:{xAxis,yAxis}) {
            ax->setLabelsVisible(false); ax->setLineVisible(false);
            ax->setGridLineVisible(true); ax->setGridLinePen(QPen(GRID));
        }
        xAxis->setGridLinePen(QPen(QColor("#1f5c1f")));
        xAxis->setMinorGridLineVisible(true); xAxis->setMinorGridLinePen(QPen(GRID));
        chart->addAxis(xAxis,Qt::AlignBottom); chart->addAxis(yAxis,Qt::AlignLeft);
        chart->setMargins(QMargins(0,0,0,0));

        trace=new QLineSeries(); trace->setPen(QPen(TRACE,2));
        chart->addSeries(trace); trace->attachAxis(xAxis); trace->attachAxis(yAxis);
        wiper=new QLineSeries(); wiper->setPen(QPen(QColor("#003300"),10));
        chart->addSeries(wiper); wiper->attachAxis(xAxis); wiper->attachAxis(yAxis);
        auto* view=new QChartView(chart); view->setRenderHint(QPainter::Antialiasing);
        view->setStyleSheet("background:#000000;border:0px;");
        root->addWidget(view,70);

        auto* panel=new QVBoxLayout(); panel->setSpacing(10);
        bpmTitle=label("HR  bpm",BPM_COLOR,18);
        bpmValue=label("--",BPM_COLOR,96,true); bpmValue->setAlignment(Qt::AlignCenter);
        panel->addWidget(bpmTitle); panel->addWidget(bpmValue);
        leadsBox=label("LEADS OFF\nCHECK ELECTRODES",BG,18,true);
        leadsBox->setAlignment(Qt::AlignCenter);
        leadsBox->setStyleSheet("background:#000000;color:#000000;padding:14px;");
        panel->addWidget(leadsBox); panel->addStretch(1);
        diagnostics=label("Sampling: -- Hz | Drop: --%",DIAG,12);
        panel->addWidget(diagnostics);
        auto* side=new QWidget(); side->setLayout(panel); side->setFixedWidth(340);
        root->addWidget(side,30);
    }
    QLabel* label(const QString& text,const QColor& color,int size,bool bold=false) {
        auto* l=new QLabel(text);
        l->setStyleSheet(QString("color:%1;font-family:Consolas,monospace;"
                                 "font-size:%2px;font-weight:%3;")
                         .arg(color.name()).arg(size).arg(bold?"bold":"normal"));
        return l;
    }
    void readSerial() {
        serialBuffer+=serial.readAll();
        while(true) {
            int n=serialBuffer.indexOf('\n'); if(n<0) break;
            QByteArray line=serialBuffer.left(n).trimmed(); serialBuffer.remove(0,n+1);
            auto p=line.split(',');
            if(p.size()!=4) { ++dropped; continue; }
            bool a,b,c,d; Sample s;
            s.raw=p[0].toInt(&a); s.leadsOff=p[1].toInt(&b);
            s.beat=p[2].toInt(&c); s.bpm=p[3].toInt(&d);
            if(!(a&&b&&c&&d)) { ++dropped; continue; }
            samples.push_back(s); ++received;
        }
    }
    void simulateOne() {
        const double rr=60.0/72.0, phase=std::fmod(simTime,rr)/rr;
        auto g=[](double p,double c,double w){double d=p-c;return std::exp(-d*d/w);};
        double v=.10*g(phase,.20,.0009)-.15*g(phase,.47,.00015)
                +g(phase,.50,.00012)-.25*g(phase,.53,.00020)
                +.30*g(phase,.70,.0025);
        v+=.05*std::sin(2*M_PI*POWER_LINE_HZ*simTime);
        v+=.02*noise(rng); v+=.10*std::sin(2*M_PI*.25*simTime);
        samples.push_back({std::clamp(int(512+v*300),0,1023),0,0,72});
        ++received; simTime+=1.0/FS;
    }
    void tick() {
        if(simulation) {
            simAccumulator+=1.0/60.0;
            while(simAccumulator>=1.0/FS) {
                simulateOne(); simAccumulator-=1.0/FS;
            }
        }
        std::vector<int> raw;
        bool lastOff=leadsOff; int lastBpm=hardwareBpm; int count=0;
        while(!samples.empty()) {
            Sample s=samples.front(); samples.pop_front();
            raw.push_back(s.raw); lastOff=s.leadsOff!=0; lastBpm=s.bpm;
            if(++count>4*N_WIN) break;
        }
        leadsOff=lastOff; hardwareBpm=lastBpm; total+=count;
        qint64 now=elapsed.elapsed();
        for(int r:raw) {
            double y=filter.process((r-512.0)/300.0);
            if(detector.update(y,now)) beatUntil=now+120;
            double a=std::abs(y);
            if(a>envPeak) envPeak=a; else envPeak*=.9995;
            double gain=std::min(.9/std::max(envPeak,.05),8.0);
            buffer[writeIndex]=std::clamp(y*gain,-1.15,1.55);
            for(int k=1;k<WIPER_SAMPLES;k++)
                buffer[(writeIndex+k)%N_WIN]=qQNaN();
            writeIndex=(writeIndex+1)%N_WIN;
        }
        render();
    }
    void render() {
        // one replace() call per series instead of clear() + 1000 append() calls
        QList<QPointF> pts; pts.reserve(N_WIN);
        for(int i=0;i<N_WIN;i++)
            if(std::isfinite(buffer[i])) pts.append(QPointF(double(i)/FS,buffer[i]));
        trace->replace(pts);
        double wx=double(writeIndex)/FS;
        wiper->replace(QList<QPointF>{QPointF(wx,-1.2),QPointF(wx,1.6)});

        int bpm=detector.bpm?detector.bpm:hardwareBpm;
        bool danger=!leadsOff&&bpm>0&&(bpm>BPM_TACHY||bpm<BPM_BRADY);
        bpmValue->setText(leadsOff?"--":QString::number(bpm)+
                          (elapsed.elapsed()<beatUntil?" ♥":""));
        bpmValue->setStyleSheet(QString("color:%1;font-family:Consolas,monospace;"
                                        "font-size:96px;font-weight:bold;")
                                .arg((danger?DANGER:BPM_COLOR).name()));
        if(leadsOff&&(elapsed.elapsed()/500)%2==0)
            leadsBox->setStyleSheet("background:#FFB000;color:#000000;padding:14px;"
                                    "font-family:Consolas,monospace;font-size:18px;font-weight:bold;");
        else
            leadsBox->setStyleSheet("background:#000000;color:#000000;padding:14px;"
                                    "font-family:Consolas,monospace;font-size:18px;font-weight:bold;");
        double rate=received+dropped, dropPct=rate?100.0*dropped/rate:0.0;
        double seconds=std::max(elapsed.elapsed()/1000.0,1e-3);
        diagnostics->setText(QString("Sampling: %1 Hz | Drop Rate: %2%")
                             .arg(received/seconds,5,'f',1).arg(dropPct,0,'f',1));
    }

    QChart* chart=nullptr; QValueAxis *xAxis=nullptr,*yAxis=nullptr;
    QLineSeries *trace=nullptr,*wiper=nullptr;
    QLabel *bpmTitle=nullptr,*bpmValue=nullptr,*leadsBox=nullptr,*diagnostics=nullptr;
    QTimer guiTimer; QSerialPort serial; QByteArray serialBuffer;
    std::deque<Sample> samples; ECGFilter filter; BeatDetector detector;
    QVector<double> buffer;
    int writeIndex=0,hardwareBpm=0,total=0,received=0,dropped=0;
    bool leadsOff=false,simulation=false;
    double envPeak=.5,simTime=0,simAccumulator=0;
    qint64 beatUntil=0;
    QElapsedTimer elapsed;
    std::mt19937 rng{0}; std::normal_distribution<double> noise{0,1};
};

int main(int argc,char* argv[]) {
    QApplication app(argc,argv);
    QCommandLineParser parser; parser.setApplicationDescription("ECG patient-monitor replica");
    parser.addHelpOption();
    QCommandLineOption port({"p","port"},"Serial port, e.g. COM4","port");
    QCommandLineOption baud({"b","baud"},"Serial baud rate","baud","115200");
    QCommandLineOption simulate("simulate","Run with synthetic ECG data");
    parser.addOption(port); parser.addOption(baud); parser.addOption(simulate);
    parser.process(app);

    MonitorWindow window;
    if(parser.isSet(simulate)||!parser.isSet(port)) {
        if(!parser.isSet(simulate)) qInfo()<<"No --port given; starting in --simulate mode.";
        window.enableSimulation();
    } else {
        bool ok=false; int rate=parser.value(baud).toInt(&ok);
        if(!window.openSerial(parser.value(port),ok?rate:115200)) return 1;
    }
    window.show(); return app.exec();
}

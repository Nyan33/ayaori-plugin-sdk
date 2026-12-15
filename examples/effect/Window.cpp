// SPDX-License-Identifier: GPL-3.0-only
// Exercise only our local CMake-built companion, never a package selected
// from a scan. Compare the package to the separate trusted build outputs.
#include "ayeditor.h"
#include <QApplication>
#include <QCheckBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibrary>
#include <cstdio>
#include <stdexcept>

namespace {
QByteArray read(const QString& path,qint64 max){
    QFile file(path);
    if(QFileInfo(path).isSymLink() || !file.open(QIODevice::ReadOnly) ||
       file.size()<1 || file.size()>max)throw std::runtime_error("bad local fixture");
    auto data=file.readAll();
    if(data.size()!=file.size())throw std::runtime_error("short file");
    return data;
}
QByteArray hash(const QString& path){
    return QCryptographicHash::hash(read(path,33554432),QCryptographicHash::Sha256).toHex();
}
struct Slot {bool reject=false;float value=1;QList<int> events;};
int32_t readValue(void* c,uint32_t id,float* value){
    if(id!=4101 || !value)return 0;
    *value=static_cast<Slot*>(c)->value;return 1;
}
int32_t edit(void* c,uint32_t act,uint32_t id,float value){
    if(id!=4101)return 0;
    auto& s=*static_cast<Slot*>(c);
    s.events.append(int(act));
    if(act==AY_EDIT_SET && s.reject)return 0;
    if(act==AY_EDIT_END)s.value=value;
    return 1;
}
}
#define CHECK(x) do { if(!(x))throw std::runtime_error(#x); } while(false)

int main(int argc,char** argv) try {
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    const auto paths=app.arguments();
    CHECK(paths.size()==4);
    QDir package(paths[1]);
    const auto sidecar=QJsonDocument::fromJson(read(package.filePath("editor.json"),4096)).object();
    const auto name=QFileInfo(paths[2]).fileName();
    const auto processor=QFileInfo(paths[3]).fileName();
    CHECK(sidecar.size()==7 && sidecar["format"]=="ayeditor" && sidecar["abi"].toInt()==1 &&
           sidecar["id"]=="org.ayaori.pulsegate" && sidecar["backend"]=="qt6-widgets" &&
           sidecar["module"]==name && name!=processor);
    CHECK(hash(paths[2])==hash(package.filePath(name)) && sidecar["sha256"].toString().toLatin1()==hash(paths[2]));
    CHECK(hash(paths[3])==hash(package.filePath(processor)) &&
          sidecar["processorSha256"].toString().toLatin1()==hash(paths[3]));
    QLibrary library(package.filePath(name));
    library.setLoadHints(QLibrary::ResolveAllSymbolsHint);
    auto entry=reinterpret_cast<AyEditorEntryV1>(library.resolve("ayaori_editor_v1"));
    CHECK(entry && !entry(0) && !entry(2));
    const auto* ui=entry(1);
    CHECK(ui && QString::fromUtf8(ui->id)=="org.ayaori.pulsegate" && !ui->meterBytes);
    Slot s;
    const AyEditorHostV1 base{AY_EDITOR_ABI_V1,sizeof(AyEditorHostV1),&s,readValue,edit,
        [](void*,uint32_t,uint32_t,float)->int32_t{return 0;},
        [](void*,uint8_t*,uint32_t)->uint32_t{return 0;},nullptr,0,0};
    CHECK(!ui->create(nullptr));
    auto* handle=ui->create(&base);
    CHECK(handle && !ui->visible(handle) && ui->show(handle) && ui->show(handle));
    app.processEvents();
    QCheckBox* box=nullptr;
    for(auto* window:QApplication::topLevelWidgets())
        if(window->windowTitle()=="PulseGate")box=window->findChild<QCheckBox*>();
    CHECK(box && box->isChecked());
    box->click();
    CHECK((!box->isChecked() && !s.value && s.events==QList<int>{AY_EDIT_BEGIN,AY_EDIT_SET,AY_EDIT_END}));
    s.reject=true;s.events.clear();
    box->click();
    CHECK((!box->isChecked() && !s.value && s.events==QList<int>{AY_EDIT_BEGIN,AY_EDIT_SET,AY_EDIT_CANCEL}));
    box->window()->close();
    CHECK(!ui->visible(handle));s.value=1;
    CHECK(ui->show(handle) && box->isChecked());
    ui->close(handle);ui->close(handle);
    CHECK(!ui->visible(handle));
    ui->destroy(handle);app.processEvents();library.unload();
    std::puts("Qt6 effect companion: no asset, native close, gestures, rollback and reopen OK");
    return 0;
} catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}

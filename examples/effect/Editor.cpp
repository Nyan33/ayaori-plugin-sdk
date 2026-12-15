// SPDX-License-Identifier: GPL-3.0-only
// One native modeless editor. Uses the host's Qt event loop and standard
// software-painted widgets. No editor process, GPU, GLB or instrument bank.
#include "ayeditor.h"
#include "ay_editor_export.h"
#include <QApplication>
#include <QCheckBox>
#include <QSignalBlocker>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

namespace {
constexpr uint32_t gate=4101;
struct Panel final : QWidget {
    AyEditorHostV1 host;
    QCheckBox* toggle;
    explicit Panel(const AyEditorHostV1& source):host(source){
        host.asset=nullptr;host.assetBytes=0;
        setWindowTitle("PulseGate");
        setAttribute(Qt::WA_DeleteOnClose,false);
        auto* layout=new QVBoxLayout(this);
        toggle=new QCheckBox("Open only on MIDI notes",this);
        layout->addWidget(toggle);
        connect(toggle,&QCheckBox::clicked,this,[this](bool on){
            float old=0;
            if(host.read(host.context,gate,&old)==1 && old!=float(on) &&
               host.edit(host.context,AY_EDIT_BEGIN,gate,old)==1){
                if(host.edit(host.context,AY_EDIT_SET,gate,float(on))!=1 ||
                   host.edit(host.context,AY_EDIT_END,gate,float(on))!=1)
                    host.edit(host.context,AY_EDIT_CANCEL,gate,old);
            }
            refresh();
        });
        auto* timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this]{if(isVisible())refresh();});
        timer->start(60);
    }
    void refresh(){
        float value=0;
        const QSignalBlocker block(toggle);
        const bool ok=host.read(host.context,gate,&value)==1 && (value==0 || value==1);
        toggle->setEnabled(ok);toggle->setChecked(ok && value==1);
    }
};
void* create(const AyEditorHostV1* host) try {
    if(!qApp || QThread::currentThread()!=qApp->thread() || !host ||
       host->size<sizeof(*host) || host->abi!=AY_EDITOR_ABI_V1 || host->reserved ||
       !host->read || !host->edit || !host->preview || !host->meters ||
       (host->assetBytes && !host->asset))return nullptr;
    return new Panel(*host);
} catch(...){return nullptr;}
int32_t show(void* raw) try {
    if(!raw)return 0;
    auto& p=*static_cast<Panel*>(raw);
    p.refresh();p.show();p.raise();p.activateWindow();return p.isVisible();
} catch(...){return 0;}
int32_t visible(const void* raw){return raw && static_cast<const Panel*>(raw)->isVisible();}
void hide(void* raw){if(raw)static_cast<Panel*>(raw)->hide();}
void destroy(void* raw){delete static_cast<Panel*>(raw);}
}
extern "C" AY_EDITOR_EXPORT const AyEditorV1* ayaori_editor_v1(uint32_t abi) {
    static const AyEditorV1 editor{
        AY_EDITOR_ABI_V1,sizeof(AyEditorV1),0,0,"org.ayaori.pulsegate",
        create,show,visible,hide,destroy
    };
    return abi==AY_EDITOR_ABI_V1?&editor:nullptr;
}

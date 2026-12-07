#pragma once

#include <X11/X.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xfixes.h>
#include <csignal>
#include <unistd.h> // for pid_t

#include "ipc-server.h"
#include "signal.h"
#include "x11-types.h"

class Client;
class Root;
class XConnection;

class XMainLoop {
public:
    XMainLoop(XConnection& X, Root* root);
    ~XMainLoop();
    void scanExistingClients();
    void run();
    //! quit the main loop as soon as possible (async-signal-safe)
    void quit();
    //! interrupt the wait for events in run() (async-signal-safe)
    void wakeUp();
    using EventHandler = void (XMainLoop::*)(XEvent*);
    //! a child process exited with the given status
    Signal_<std::pair<pid_t, int>> childExited;

    void dropEnterNotifyEvents(bool force);
private:
    // members
    XConnection& X_;
    Root* root_;
    volatile sig_atomic_t aboutToQuit_;
    //! a pipe written by wakeUp() such that a signal that arrives right
    //! before select() still interrupts it
    int wakeUpPipe_[2] = { -1, -1 };
    EventHandler handlerTable_[LASTEvent];
    int xfixesEventBase_ = LASTEvent;
    int xfixesErrorBase_ = 0;

    void collectZombies();
    // event handlers
    void buttonpress(XButtonEvent* be);
    void buttonrelease(XButtonEvent* event);
    void clientmessage(XClientMessageEvent* event);
    void createnotify(XCreateWindowEvent* event);
    void configurerequest(XConfigureRequestEvent* cre);
    void configurenotify(XConfigureEvent* event);
    void destroynotify(XUnmapEvent* event);
    void enternotify(XCrossingEvent* ce);
    void expose(XEvent* event);
    void focusin(XFocusChangeEvent* event);
    void keypressOrRelease(XKeyEvent* event);
    void mappingnotify(XMappingEvent* event);
    void motionnotify(XMotionEvent* event);
    void mapnotify(XMapEvent* event);
    void maprequest(XMapRequestEvent* mapreq);
    void selectionclear(XSelectionClearEvent* event);
    void selectionnotify(XFixesSelectionNotifyEvent* event);
    void propertynotify(XPropertyEvent* event);
    void unmapnotify(XUnmapEvent* event);

    void focusedClientChanges(Client* newFocus);
    Client* lastFocus_ = {}; // the old value of clients.focus
    void setInputFocus(Client* newFocus);

    bool duringEnterNotify_ = false; //! whether we are in enternotify()
    bool duringFocusIn_ = false; //! whether we are in focusin()

    static IpcServer::CallResult callCommand(const std::vector<std::string>& call);


    // handlers of events from hlwm
    void draggedClientChanges(Client* draggedClient);
};

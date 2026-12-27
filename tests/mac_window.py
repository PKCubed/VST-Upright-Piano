#!/usr/bin/env python3
"""Mac only: opens the plugin window, takes a picture of the screen (dist/mac-window.png) and closes it. A person has to look at the picture."""
import os,subprocess,threading,time,pedalboard
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); p=pedalboard.load_plugin(R+'/bin/mac/UprightPiano.vst3'); stop=threading.Event()
def snap(): time.sleep(5); subprocess.call(['screencapture','-x',R+'/dist/mac-window.png']); stop.set()
threading.Thread(target=snap).start(); p.show_editor(stop); print('ok   window opened and closed')

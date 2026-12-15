const {contextBridge, ipcRenderer} = require('electron')
contextBridge.exposeInMainWorld('talktle', {
  listen: callback => ipcRenderer.on('update', (_, data) => callback(data)),
  menu: () => ipcRenderer.send('menu'),
  move: action => ipcRenderer.send('move', action)
})

const {spawn} = require('node:child_process')
const path = require('node:path')
const mac = process.platform === 'darwin'
const target = mac ? 'Talktle.app/Contents/MacOS/Talktle' : 'Talktle/Talktle.exe'
const child = spawn(path.resolve(__dirname,'../.build',target), [], {
  detached:true, stdio:'ignore'
})
child.on('error', error => {
  console.error(error.message, mac ? 'Run sh build-mac.sh' : 'Run .\\build.ps1')
  process.exitCode = 1
})
child.unref()

const {app, BrowserWindow, Menu, nativeImage, Tray, ipcMain, screen} = require('electron')
const path = require('node:path')
const fs = require('node:fs')
const assert = require('node:assert/strict')
const smoke = process.argv.includes('--smoke')
const sprites = process.argv.includes('--sprites')
const bench = process.argv.includes('--bench')
if (sprites) app.commandLine.appendSwitch('force-device-scale-factor','1')
const width = 120, height = 135
const output = path.join(__dirname, '.smoke')
if (process.platform === 'darwin') app.dock.hide()
if (smoke || sprites || bench) {
  fs.mkdirSync(output, {recursive:true})
  app.setPath('userData', output)
}

let win, tray, menu, config, prefs, origin
const send = extra => win.webContents.send('update', {...config, ...extra})

function apply(change = {}) {
  Object.assign(config, change)
  win.setIgnoreMouseEvents(config.pass)
  win.setAlwaysOnTop(config.top)
  win.setOpacity(config.opacity)
  send()
  if (Object.keys(change).length && !smoke) {
    try { fs.writeFileSync(prefs, JSON.stringify(config)) }
    catch (error) { console.error('설정 저장 실패', error) }
  }
  const toggle = (label,key) => ({
    label, type:'checkbox', checked:config[key], click:() => apply({[key]:!config[key]})
  })
  const choices = (key,values,format) => values.map(value => ({
    label:format(value), type:'radio', checked:value === config[key],
    click:() => apply({[key]:value})
  }))
  menu = Menu.buildFromTemplate([
    {label:'자세 확인 · 다시 시작', click:() => send({reset:true})},
    {label:'알림 주기', submenu:choices('seconds', intervals, s =>
      s === 20 ? '20초 체험' : s / 60 + '분')},
    toggle('항상 위에 표시','top'),
    toggle('클릭 통과 · 7초 뒤 자동 초기화','pass'),
    {label:'불투명도', submenu:choices('opacity',[1,.8,.6,.4],v => v * 100 + '%')},
    {label:'화면 가운데로', click:() => win.center()},
    {type:'separator'},
    {label:'Talktle 종료', click:() => app.quit()}
  ])
  tray?.setContextMenu(menu)
}

function move(action) {
  const {x,y} = screen.getCursorScreenPoint()
  if (action === 'start') {
    const [left,top] = win.getPosition()
    origin = {x:x-left, y:y-top}
  } else if (origin && action === 'drag') {
    const area = screen.getDisplayNearestPoint({x,y}).workArea
    const clamp = (v,min,max) => Math.min(max,Math.max(min,v))
    win.setPosition(clamp(x-origin.x,area.x,area.x+area.width-width),
      clamp(y-origin.y,area.y,area.y+area.height-height))
  }
}

const wait = ms => new Promise(resolve => setTimeout(resolve,ms))
async function exportSprites() {
  const page = win.webContents
  await page.insertCSS('* { animation:none!important; transition:none!important }')
  const stride = width * 4
  const atlas = Buffer.alloc(stride * height * 81)
  for (let i = 0; i <= 80; ++i) {
    send({preview:i/80})
    await page.executeJavaScript('new Promise(done => requestAnimationFrame(() => requestAnimationFrame(() => done(true))))')
    const shot = await page.capturePage()
    assert.deepEqual(shot.getSize(), {width,height})
    const pixels = shot.toBitmap()
    for (let row = 0; row < height; ++row) {
      const offset = (Math.floor(i/9)*height+row)*9 + i%9
      pixels.copy(atlas, offset*stride, row*stride, (row+1)*stride)
    }
  }
  const bitmap = nativeImage.createFromBitmap(atlas,{width:9*width,height:9*height})
  fs.writeFileSync(path.join(__dirname,'assets','talktle.png'),bitmap.toPNG())
}

async function verify() {
  assert.deepEqual(win.getContentSize(), [width, height])
  assert.equal(tray.isDestroyed(), false)
  assert(menu.items.some(item => item.label === 'Talktle 종료' && item.enabled))
  if (process.platform === 'darwin') assert.equal(app.dock.isVisible(), false)
  const js = code => win.webContents.executeJavaScript(code)
  apply({pass:true, opacity:.8, top:false})
  assert.equal(win.isAlwaysOnTop(),false)
  apply({pass:false, opacity:1, top:true})
  assert.equal(win.isAlwaysOnTop(),true)
  for (let i=0; i<=4; i++) {
    send({preview:i/4})
    await wait(i === 4 ? 950 : 550)
    const shot = await win.webContents.capturePage()
    assert(!shot.isEmpty())
    fs.writeFileSync(path.join(output, i+'.png'),shot.toPNG())
  }
  const due = 'document.querySelector("button").classList.contains("due")'
  assert(await js(due))
  const mouse = (type,x) => win.webContents.sendInputEvent({type,x,y:105,button:'left',clickCount:1,modifiers:type==='mouseMove'?['leftButtonDown']:[]})
  win.focus()
  await js("window.trace=[]; for(const name of ['pointerdown','pointermove','pointerup','click']) document.addEventListener(name,e=>trace.push([name,e.clientX,e.screenX,e.detail]))")
  await wait(200)
  mouse('mouseDown',30)
  await wait(80)
  mouse('mouseMove',55)
  await wait(80)
  mouse('mouseUp',55)
  await wait(250)
  console.log(await js('trace'))
  assert(await js(due), 'drag should preserve alert')
  mouse('mouseDown',35)
  mouse('mouseUp',35)
  await wait(500)
  assert.equal(await js(due),false)
  assert(await js('document.querySelector("button").classList.contains("hide")'))
  console.log('Talktle smoke OK')
}

let intervals
async function launch() {
  const timer = await import('./timer.mjs')
  intervals = timer.intervals
  prefs = path.join(app.getPath('userData'),'talktle.json')
  let raw
  try { raw = JSON.parse(fs.readFileSync(prefs,'utf8')) }
  catch (error) { if (error.code !== 'ENOENT') console.warn(error.message) }
  config = timer.settings(bench ? {} : raw)
  const area = screen.getPrimaryDisplay().workArea
  win = new BrowserWindow({
    width,height,frame:false,transparent:true,resizable:false,skipTaskbar:true,
    x:area.x+area.width-width-25,y:area.y+area.height-height-20,show:false,
    webPreferences:{preload:path.join(__dirname,'preload.cjs'),sandbox:true}
  })
  win.setMenu(null)
  win.on('closed', () => app.quit())
  ipcMain.on('menu', () => menu.popup({window:win}))
  ipcMain.on('move', (_,action) => move(action))
  await win.loadFile('index.html')
  const icon = nativeImage.createFromPath(path.join(__dirname,'shell.png')).crop({x:0,y:61,width:72,height:72})
  assert(!icon.isEmpty())
  tray = new Tray(icon.resize({width:20,height:18}))
  tray.setToolTip('Talktle · 우클릭으로 설정')
  apply()
  win.showInactive()

  if (bench) setTimeout(() => app.quit(), 25000)
  if (sprites) {
    await exportSprites()
    app.quit()
  } else if (smoke) {
    await verify()
    app.quit()
  }
}
if (!app.requestSingleInstanceLock()) app.quit()
else app.whenReady().then(launch).catch(error => {
  console.error(error)
  app.exit(1)
})

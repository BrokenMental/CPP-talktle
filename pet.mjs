import {frame, shell} from './timer.mjs'

const button = document.querySelector('button')
const head = document.querySelector('#head')
const dome = document.querySelector('#dome')
let config, start, pointer

function paint(progress, alert) {
  const x = 49 + 82 * Math.pow(progress, .52)
  const y = 130 - 40 * progress ** 1.8
  head.style.transform = 'translate(' + x + 'px,' + y + 'px)'
  for (const line of document.querySelectorAll('#neck path')) {
    line.style.d = 'path("M 52 141 Q ' + (x - 14) + ' 147 ' + x + ' ' + y + '")'
  }
  document.querySelector('#legs').style.transform = 'scale(' + Math.min(1, progress * 4) + ')'
  dome.setAttribute('fill', 'rgb(' + shell(progress) + ')')
  button.classList.toggle('due', alert)
  button.classList.toggle('hide', progress === 0)
}

function reset() {
  start = performance.now()
  paint(0, false)
}

function tick() {
  if (!config) return
  const state = frame((performance.now() - start) / 1000, config)
  if (state.reset) reset()
  else paint(state.progress, state.alert)
}

window.talktle.listen(data => {
  if (data.reset || config?.seconds !== data.seconds) reset()
  config = data
  if (data.preview !== undefined) {
    clearInterval(timer)
    paint(data.preview, data.preview === 1)
  }
})
const timer = setInterval(tick, 250)
reset()

button.oncontextmenu = event => {
  event.preventDefault()
  window.talktle.menu()
}
button.onpointerdown = event => {
  if (event.button !== 0 || !event.isPrimary) return
  button.setPointerCapture(event.pointerId)
  pointer = {x:event.clientX, y:event.clientY, id:event.pointerId, moved:false}
  window.talktle.move('start')
}
button.onpointermove = event => {
  if (pointer?.id !== event.pointerId) return
  if (Math.hypot(event.clientX-pointer.x,event.clientY-pointer.y) > 4) pointer.moved = true
  if (pointer.moved) window.talktle.move('drag')
}
button.onpointerup = event => {
  if (pointer?.id !== event.pointerId) return
  if (!pointer.moved && Math.hypot(event.clientX-pointer.x,event.clientY-pointer.y) <= 4) reset()
  pointer = null
}
button.onpointercancel = () => { pointer = null }
button.onclick = event => { if (event.detail === 0) reset() }

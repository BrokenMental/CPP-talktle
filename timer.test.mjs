import {test} from 'node:test'
import assert from 'node:assert/strict'
import {settings, shell, frame, pose} from './timer.mjs'

test('start tucked in, then emerge sideways without clipping', () => {
  assert.deepEqual(pose(.05), pose(0))
  assert.equal(pose(0).legs, 0)
  for (let i = 6; i <= 100; i++) {
    const p = pose(i / 100)
    assert(p.x > pose((i - 1) / 100).x)
    assert(p.x + 34 * p.scale <= 160)
  }
})

test('default cycle and five distinct colors', () => {
  const config = settings()
  assert.equal(config.seconds, 1200)
  const stages = [0,300,600,900,1200].map(s => frame(s, config).progress)
  assert.deepEqual(stages, [0,.25,.5,.75,1])
  assert.equal(new Set(stages.map(p => shell(p).join())).size, 5)
  assert.deepEqual(shell(1), [246,87,80])
})
test('wait for touch until reset', () => {
  assert.deepEqual(frame(9000,settings()), {progress:1, alert:true, reset:false})
  assert.equal(frame(0,settings()).alert,false)
})
test('pass through keeps alert for seven seconds', () => {
  const config = settings({pass:true,seconds:20})
  assert.equal(frame(19.99,config).alert,false)
  assert.equal(frame(20,config).alert,true)
  assert.equal(frame(26.99,config).reset,false)
  assert.equal(frame(27,config).reset,true)
})
test('invalid preferences fall back safely', () => {
  assert.deepEqual(settings({seconds:0,opacity:0,pass:'true'}),settings())
  assert.deepEqual(settings(null),settings())
})

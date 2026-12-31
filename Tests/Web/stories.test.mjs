// The scripts of everybody who is not part of the campaign: stories of the people in the street, at counters and on patrol, machines that talk
// to each other, and the first words of the people of a battle royale.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {FEATS, FOLK, ROYALE, SCRIPTS, TALKS} from '../../site/play/data.mjs';
import {Game} from '../../site/play/game.mjs';
import {Person} from '../../site/play/traffic.mjs';
import {Chat, cityTalk, patrolTalk, storyAt, storyFor, storyOnPatrol} from '../../site/play/talk.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const sound = name => fs.existsSync(new URL(`../../site/play/sound/${name}.mp3`, import.meta.url));
const quiet = options => {
  const g = new Game({level: 3, lesson: 99, place: 'city', ...options});
  g.traffic.people = []; g.traffic.cars = []; g.traffic.maintain = () => {}; g.heist.update = () => {}; g.errands.update = () => {}; g.folk.fill = () => {};
  return g;
};
/** Somebody right in front of the player, who looks at them. */
const beside = (g, more) => { const p = g.player, o = new Person(p.x + 1.4, p.y, !!more.cop); Object.assign(o, {folk: !more.cop, state: 'post', talk: 0, turnTo: 0, wait: 99, z: p.z, ...more}); p.yaw = 0; g.traffic.people.push(o); return o; };
const step = (g, more) => g.update(1 / 30, {...STILL, ...more});
const heard = g => g.events.filter(e => e.type === 'voice').map(e => e.name);
const ask = (g, words) => { const k = g.talks.view.answers.indexOf(words); assert.ok(k >= 0, `${words} in ${g.talks.view && g.talks.view.answers}`); g.talks.choose(k); };

test('every line of every script is recorded, and all of them are different', () => {
  const words = new Set();
  for (const s of SCRIPTS.stories) {
    for (const [k, text] of [s.first, s.second, s.again].entries()) { assert.ok(sound(`${s.voice}Who${k + 1}`), s.voice + k); assert.ok(!words.has(text)); words.add(text); }
    assert.ok(s.name && s.where && s.asked);
  }
  assert.equal(SCRIPTS.intro.all.length, ROYALE.characters.length);
  SCRIPTS.intro.all.forEach((text, k) => assert.ok(sound(`R${k}_Intro1`), text));
  SCRIPTS.banter.all.forEach(([from, to], k) => { for (const name of [`${from}TalkA${k + 1}`, `${to}TalkB${k + 1}`]) { assert.ok(sound(name), name); if (name.startsWith('B_')) assert.ok(sound('BM' + name.slice(1)), name); } });
});
test('a story belongs to one voice, and whoever asks twice has heard it', () => {
  const all = new Set();
  FOLK.roles.forEach((r, role) => { for (const woman of [true, false]) {
    const n = storyFor(role, woman);
    if (n < 0) { assert.ok(woman && !r.woman[0]); continue; }
    all.add(n);
    assert.equal(SCRIPTS.stories[n].voice, r.voice + (woman ? 'W' : 'M'));
    const list = cityTalk(role, woman, 'Hello', 'Hello.', false, n), c = new Chat(list);
    assert.ok(c.open.length <= 5);
    c.choose(c.open.findIndex(k => c.line[2][k][0] === SCRIPTS.ask));
    assert.equal(c.line[0], SCRIPTS.stories[n].voice + 'Who1');
    c.choose(0);
    assert.equal(c.at, list.ends);
    assert.equal(c.line[1], SCRIPTS.stories[n].second);
  } });
  FOLK.keepers.forEach((k, kind) => { all.add(storyAt(kind)); assert.equal(SCRIPTS.stories[storyAt(kind)].voice, k.voice); });
  for (const woman of [true, false]) { all.add(storyOnPatrol(woman)); assert.equal(patrolTalk(woman).story, storyOnPatrol(woman)); }
  assert.equal(all.size, SCRIPTS.stories.length);
});
test('somebody in the street tells who they are; it counts once, is worth something, and they remember it', () => {
  const g = quiet({money: 0}), o = beside(g, {role: 4, woman: true}), n = storyFor(4, true), bits = () => g.records.of('stories');
  step(g, {use: true});
  assert.ok(g.talks.on);
  ask(g, SCRIPTS.ask);
  assert.equal(bits(), 0);
  assert.equal(g.talks.view.who, `${SCRIPTS.stories[n].name}, ${FOLK.roles[4].title}`);
  ask(g, SCRIPTS.stories[n].asked);
  assert.equal(bits(), 1 << n);
  assert.equal(g.folk.money, SCRIPTS.pays);
  assert.deepEqual(heard(g).slice(-2), [`${SCRIPTS.stories[n].voice}Who1`, `${SCRIPTS.stories[n].voice}Who2`]);
  assert.ok(g.events.some(e => e.type === 'story' && e.n === n));
  ask(g, 'Goodbye.');
  o.talk = 0;
  step(g); step(g, {use: true});
  assert.equal(g.talks.view.who, `${SCRIPTS.stories[n].name}, ${FOLK.roles[4].title}`);
  assert.equal(g.talks.view.text, SCRIPTS.stories[n].again);
  assert.ok(!g.talks.view.answers.includes(SCRIPTS.ask) && g.talks.view.answers.includes(TALKS.questions[0]));
  g.talks.close();
  // Another one with the same voice does not tell the same story.
  g.traffic.people = [];
  const other = beside(g, {role: 4, woman: true});
  assert.ok(!g.folk.hasStory(other, n));
  g.folk.talkTo(other);
  assert.equal(g.talks.view.who, FOLK.roles[4].title);
  assert.equal(g.folk.money, SCRIPTS.pays);
});
test('joggers and couriers stop for their own story, and only for that', () => {
  for (const role of [1, 5]) {
    const g = quiet(), o = beside(g, {role, woman: false});
    g.folk.talkTo(o);
    assert.deepEqual(g.talks.view.answers, [SCRIPTS.ask, 'Goodbye.']);
    ask(g, SCRIPTS.ask); ask(g, SCRIPTS.stories[storyFor(role, false)].asked); ask(g, 'Goodbye.');
    g.folk.talkTo(o);
    assert.ok(!g.talks.on);
    assert.equal(heard(g).at(-1), SCRIPTS.stories[storyFor(role, false)].voice + 'Who3');
  }
});
test('an officer on patrol has time, but not while somebody is wanted', () => {
  const g = quiet(), o = beside(g, {cop: true, woman: true, state: 'idle', clock: 0});
  assert.equal(g.folk.near().talk, o);
  step(g, {use: true});
  assert.equal(g.talks.view.who, 'OFFICER');
  ask(g, SCRIPTS.ask); ask(g, SCRIPTS.stories[storyOnPatrol(true)].asked);
  assert.equal(g.records.of('stories'), 1 << storyOnPatrol(true));
  g.talks.close();
  o.talk = 0; o.engaged = true;
  assert.equal(g.folk.near(), null);
});
test('a keeper tells the story in parts, at the counter', () => {
  const g = quiet(), keeper = {keeper: true, house: {kind: 4}, x: 0, y: 0, z: 0}, n = storyAt(4), said = [];
  for (let k = 0; k < 4; ++k) { const w = g.folk.word(keeper); said.push(w.label); w.say(); }
  assert.deepEqual(said, [SCRIPTS.ask.toUpperCase(), SCRIPTS.stories[n].asked.toUpperCase(), 'HAVE A WORD', 'HAVE A WORD']);
  assert.deepEqual(heard(g), [1, 2, 3, 3].map(k => `K_HospitalWho${k}`));
  assert.equal(g.records.of('stories'), 1 << n);
});
test('the achievement counts the stories', () => {
  const feat = FEATS.feats.find(f => f.title === 'GOOD LISTENER');
  assert.ok(feat && feat.need <= SCRIPTS.stories.length && FEATS.bits.includes(feat.what));
});
test('two machines with nobody to fight talk to each other: one says, the other answers', () => {
  const g = quiet({place: 'gate', level: 8}), p = g.player, by = v => g.machines.filter(m => g.constructor && m.type === v), one = by(1)[0] || g.machines[0], other = g.machines.find(m => m !== one);
  one.type = 1; other.type = 2;
  g.murmur = world => g.banter(world); // only this
  for (const m of g.machines) { m.hunting = m !== one && m !== other; m.sightIn = 1e9; }
  Object.defineProperty(g, 'closeMachines', {value: [one, other]});
  let first = null, second = null;
  for (let t = 0; t < 60 && !second; t += 0.1) {
    Object.assign(one, {x: p.x + 9, y: p.y, z: 0}); Object.assign(other, {x: p.x + 11, y: p.y, z: 0});
    g.real += 0.1;
    g.banter(0.1);
    for (const e of g.events.splice(0)) if (e.type === 'voice') { if (first) second = e; else first = e; }
  }
  assert.ok(first && second, 'they talk');
  const k = Number(first.name.match(/TalkA(\d)/)[1]);
  assert.equal(second.name, `${SCRIPTS.banter.all[k - 1][1]}TalkB${k}`);
  assert.equal(first.text, SCRIPTS.banter.all[k - 1][2]);
  assert.ok(second.x !== first.x);
});
test('in a battle royale with people some of them call out who they are, each once', () => {
  const g = new Game({level: 5, lesson: 99, place: 'city', rivals: 1500, seed: 3}), names = [];
  for (let k = 0; k < 24 * 10; ++k) { g.royale.match.time = k / 10; g.royale.introduce(); }
  for (const e of g.events) if (e.type === 'voice' && /_Intro1$/.test(e.name)) names.push(e.name);
  assert.ok(names.length > 0 && names.length <= SCRIPTS.intro.most, String(names.length));
  assert.equal(new Set(names).size, names.length);
});

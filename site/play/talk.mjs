// Conversations: somebody says something, the player picks one of up to four answers. The rules and the words are those of
// Source/TimeTorch/TTTalkLogic.h; the words come from data.mjs.
import {FOLK, SCRIPTS, TALKS} from './data.mjs';

export const BYE = -1;

/** A conversation that goes on. Whatever leads to words that were heard already is not offered again. all: [recording, words, [[answer, next, kept]]] */
export class Chat {
  constructor(all) { Object.assign(this, {all, at: 0, seen: 0, kept: 0, over: true}); this.go(0); }
  get line() { return this.all[this.at]; }
  /** The answers one can give: numbers of line[2]. */
  get open() { return this.over ? [] : this.line[2].map((a, k) => k).filter(k => this.line[2][k][1] === BYE || !(this.seen >> this.line[2][k][1] & 1)); }
  go(to) { this.at = to; this.seen |= 1 << to; this.over = false; this.over = !this.open.length; }
  choose(k) {
    const now = this.open;
    if (!(k >= 0 && k < now.length)) return false;
    const [, next, kept] = this.line[2][now[k]];
    this.kept |= kept;
    if (next === BYE) this.over = this.left = true; else this.go(next);
    return true;
  }
}
/** Joggers and couriers have no time. */
export const hasTime = role => !!TALKS.answers[role];
/** What the people of the city know: what is new, the machines, and a floor that has no owner. */
export const cityTalk = (role, woman, id, hello, explorer = false, story = -1) => build(FOLK.roles[role].voice + (woman ? 'W' : 'M'), TALKS.answers[role] || [], id, hello, explorer, story);
/** An officer on patrol greets everybody like somebody they know. */
export const patrolTalk = woman => { const n = storyOnPatrol(woman); return build(SCRIPTS.stories[n].voice, [], ...againOf(n), false, n); };
/** Whoever has told who they are has a name from then on: an officer and a keeper only that, everybody else what they do as well. */
export const nameOf = (n, title) => SCRIPTS.stories[n].name + (n < SCRIPTS.street ? `, ${title}` : '');
/** Whoever has told their story says this from then on: [recording, words]. */
export const againOf = n => [SCRIPTS.stories[n].voice + 'Who3', SCRIPTS.stories[n].again];
/** The numbers of the stories: of somebody in the street (-1 for a role that is only played by men), behind a counter, and on patrol. */
export const storyFor = (role, woman) => role === FOLK.roles.length - 1 ? woman ? -1 : SCRIPTS.street - 1 : role * 2 + (woman ? 0 : 1);
export const storyAt = kind => SCRIPTS.street + kind;
export const storyOnPatrol = woman => SCRIPTS.street + SCRIPTS.counter + (woman ? 0 : 1);
/** voice: what the recordings begin with, answers: to the three questions, or none. The list also says whose story it is and with which line that is told. */
function build(voice, answers, id, hello, explorer, story) {
  const first = answers.length + 1, tale = SCRIPTS.stories[story];
  const ask = not => [...answers.map((a, k) => [TALKS.questions[k], k + 1, 0]).filter((q, k) => k !== not && !(explorer && k === 1)), ...(tale ? [[SCRIPTS.ask, first, 0]] : []), ['Goodbye.', BYE, 0]];
  const all = [[id, hello, ask(-1)], ...answers.map((text, k) => [`${voice}Ask${k + 1}`, text, ask(k)])];
  if (tale) all.push([voice + 'Who1', tale.first, [[tale.asked, first + 1, 0], ...ask(-1)]], [voice + 'Who2', tale.second, ask(-1)]);
  return Object.assign(all, {story: tale ? story : -1, ends: tale ? first + 1 : -1});
}
export const checkedKept = v => Number.isInteger(v) && v >= 0 ? v & TALKS.kept.all : 0;

/** The conversation of the player: one at a time, and it ends when somebody walks away. */
export class Talks {
  constructor(game) { Object.assign(this, {game, chat: null, who: '', o: null, done: null, until: 0}); }
  get on() { return !!this.chat; }
  /** What the screen shows: {who, text, answers}, or null. */
  get view() { return this.chat && {who: this.who, text: this.chat.line[1], answers: this.chat.open.map(k => this.chat.line[2][k][0])}; }
  /** done(kept): when it was brought to an end. ended(): also when the player walks away. */
  begin(o, who, all, done = null) {
    this.close();
    Object.assign(this, {o, who, chat: new Chat(all), done, named: false});
    this.game.tell('soon', {names: all.slice(1).map(l => l[0])}); // what may be said next is fetched now
    this.say();
  }
  say() {
    const [id, text] = this.chat.line, g = this.game;
    this.o.talk = 2;
    this.until = g.real + 1.4 + text.length * 0.06;
    g.folk.speak(this.o, id, this.who, text, true, true);
  }
  choose(k) {
    if (!this.chat || !this.chat.choose(k)) return false;
    if (this.chat.left) { this.finish(); return true; }
    const {all, at} = this.chat, tells = all.story >= 0 && at >= all.ends - 1;
    if (tells && !this.named) { this.named = true; this.who = nameOf(all.story, this.who); }
    this.say();
    if (tells) this.game.folk.tells(this.o, all.story, at === all.ends);
    return true;
  }
  finish() { const {done, chat} = this; this.close(); if (done) done(chat.kept); }
  close() { if (this.o) this.o.talk = Math.min(this.o.talk, 0.6); this.chat = this.o = this.done = null; }
  update() {
    if (!this.chat) return;
    const g = this.game, p = g.player, o = this.o;
    if (p.dead || g.respawn > 0 || p.car || o.down || o.state === 'flee' || (o.cop && (o.engaged || o.heist || g.traffic.level)) || !g.traffic.people.includes(o) || Math.hypot(o.x - p.x, o.y - p.y) > TALKS.away || Math.abs((o.z || 0) - p.z) > 1.7) { this.close(); return; }
    o.talk = 1; // stands still and looks at the player
    if (this.chat.over && g.real > this.until) this.finish(); // the last words are out
  }
}

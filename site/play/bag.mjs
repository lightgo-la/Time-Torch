// What the player carries: goods from the counters, the houses and the ground, to be used when they are needed. There is room for some of each kind only.
// The rules are a port of Source/TimeTorch/TTBagLogic.h; the table comes from data.mjs.
import {BAG} from './data.mjs';

export const GOODS = BAG.goods, [KIT, MEAL, PILLS, COFFEE, VITAMINS, OIL] = GOODS.keys();
export const heals = good => good === KIT || good === MEAL;
/** Explorer mode has nothing for a fight. In a battle royale only the kits lie around: nobody sells anything, and the torch does not burn. */
export const offered = (good, explorer, royale) => royale ? good === KIT : !explorer || good >= BAG.healing;

// How much there is: one number for all, four bits for each kind.
export const countOf = (all, good) => all >> 4 * good & 15;
/** The backpack has to be worn. In a battle royale everybody has the same room. */
export const roomFor = (backpack, royale) => backpack && !royale ? BAG.more : BAG.most;
export const fits = (all, good, room) => countOf(all, good) < room;
export const plus = (all, good) => all + (1 << 4 * good);
export const minus = (all, good) => countOf(all, good) > 0 ? all - (1 << 4 * good) : all;
/** What a saved number may be. More than the room without the backpack stays: it was not worn for a moment. */
export const checkedBag = all => Number.isInteger(all) && all >= 0 && all < 1 << 4 * GOODS.length && GOODS.every((_, k) => countOf(all, k) <= BAG.more) ? all : 0;

/**
 * What happens to something new: 'use', 'keep' or 'leave'. Who is hurt uses it at once; otherwise it goes into the bag. missing: health that is gone,
 * gives: what it would give, torch: 0 to 1. paid: at a counter nobody leaves anything, there it is used when the bag is full and it helps at all.
 */
export function whatWith(good, missing, gives, torch, room, paid) {
  const needed = heals(good) ? missing > 0 && missing >= 0.5 * gives : good === OIL && torch <= 0.5, helps = heals(good) ? missing > 0 : good === OIL ? torch < 0.995 : true;
  return needed ? 'use' : room ? 'keep' : helps && (paid || heals(good)) ? 'use' : 'leave';
}
/** Why somebody would use something for nothing; empty = it helps. health and torch: shares from 0 to 1. */
export const uselessGood = (good, health, torch) => heals(good) && health >= 0.995 ? 'You are not hurt.' : good === OIL && torch >= 0.995 ? 'Your torch is full.' : '';
/** What the key for healing uses: the smaller thing when it is enough. -1 = nothing there, or nothing to heal. */
export function toHeal(all, missing) {
  const kit = countOf(all, KIT) > 0, meal = countOf(all, MEAL) > 0;
  return missing <= 0 || (!kit && !meal) ? -1 : meal && (!kit || missing <= 40) ? MEAL : KIT;
}

/** The bag of the player. In a battle royale it begins empty, and the one of the city waits at home. */
export class Bag {
  constructor(game, all = 0) {
    this.game = game;
    this.all = game.rivals ? 0 : checkedBag(all);
    this.fullAt = -9;
  }
  get room() { const {backpack, rivals} = this.game; return roomFor(!!backpack, !!rivals); }
  /** The goods there can be in this mode. */
  get goods() { const g = this.game; return GOODS.map((_, k) => k).filter(k => offered(k, g.explorer, !!g.rivals)); }
  count(good) { return countOf(this.all, good); }
  set(all) { this.all = all; if (!this.game.rivals) this.game.tell('bag', {all}); }

  /** Something new, from the ground or from a counter. gives: health, when it is not as much as usual. */
  take(good, {gives = GOODS[good].amount, paid = false} = {}) {
    const g = this.game, p = g.player, room = fits(this.all, good, this.room), what = whatWith(good, p.maxHealth - p.health, gives, g.torch.fuel, room, paid);
    if (what === 'use') this.apply(good, gives);
    else if (what === 'keep') {
      this.set(plus(this.all, good));
      if (!paid) g.tell('packed', {good, count: this.count(good)});
    } else if (!paid && !room && g.real - this.fullAt > 4) { this.fullAt = g.real; g.say(`YOU CARRY ${this.count(good)} ALREADY: ${GOODS[good].name}`, 2); }
    return what;
  }
  /** Why it cannot be used now; empty = it can. */
  reason(good) {
    const g = this.game, p = g.player;
    return p.dead || g.respawn > 0 ? 'Not now.' : !this.count(good) ? 'You have none.' : uselessGood(good, p.health / p.maxHealth, g.torch.fuel);
  }
  /** Out of the bag: true when it was used. */
  use(good) {
    if (this.reason(good)) return false;
    this.set(minus(this.all, good));
    this.apply(good, GOODS[good].amount);
    return true;
  }
  /** The key for healing. */
  heal() {
    const g = this.game, p = g.player;
    if (g.explorer || p.dead || g.respawn > 0) return false;
    const good = toHeal(this.all, p.maxHealth - p.health);
    if (good >= 0) return this.use(good);
    g.say(p.health >= p.maxHealth ? 'YOU ARE NOT HURT' : 'NO FIRST-AID KIT IN YOUR BAG', 1.5);
    g.tell('no');
    return false;
  }
  /** On the ground in front of the feet; it can be taken again after some steps. */
  putDown(good, face = this.game.player.face, fan) {
    const g = this.game, p = g.player;
    if (!this.count(good) || p.car || p.dead) return false;
    this.set(minus(this.all, good));
    const {x, y, z} = g.clothes.place(face, fan);
    g.things.push({...(good === KIT ? {kind: 'health', amount: GOODS[KIT].amount} : {kind: 'good', good, amount: 1}), weapon: 0, x, y, z, held: true});
    g.tell('dropped');
    return true;
  }
  apply(good, gives) {
    const g = this.game, p = g.player;
    if (heals(good)) { p.health = Math.min(p.maxHealth, p.health + gives); g.say(`+${gives} HEALTH`, 1.2, 'good'); }
    else if (good === OIL) { g.torch.refill(1); g.say('THE TORCH IS FULL', 1.5, 'good'); }
    else if (good === PILLS) p.toughUntil = Math.max(p.toughUntil || 0, g.real) + gives;
    else p.quickUntil = Math.max(p.quickUntil || 0, g.real) + gives;
    g.tell('used', {good});
  }
}

// Loaded before Epic's web server (node -r): it has no setting for the address of the player port and would listen on every
// network address. Visitors have to come through gate.mjs, so here everything listens on this PC only.
const net = require('node:net');
const listen = net.Server.prototype.listen;
net.Server.prototype.listen = function (first, ...rest) {
  if (first !== null && typeof first === 'object' && 'port' in first) return listen.call(this, { ...first, host: '127.0.0.1' }, ...rest);
  if (typeof first === 'number' || /^\d+$/.test(first)) return listen.call(this, { port: Number(first), host: '127.0.0.1' }, ...rest.filter(a => typeof a === 'function'));
  return listen.call(this, first, ...rest);
};

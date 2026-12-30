// The support form.  node --test site/test/contact.test.mjs
import assert from 'node:assert/strict';
import test from 'node:test';
import { post } from '../src/contact.mjs';

const HOME = 'https://molecam.fyi', good = { name: 'Ann', email: 'ann@example.com', message: 'Hello\r\nthere' };
const go = async (over = {}, { origin = HOME, limit = true, broken } = {}) => {
  const mail = [], body = new URLSearchParams({ ...good, ...over }).toString();
  const env = { MAIL_TO: 'to@example.org', MAIL_FROM: 'from@example.org', LIMIT: { limit: async () => ({ success: limit }) }, EMAIL: { send: async m => { if (broken) throw new Error('x'); mail.push(m); } } };
  const headers = { Origin: origin, 'Content-Type': 'application/x-www-form-urlencoded', 'Content-Length': String(body.length) };
  return { ...await post(new Request(`${HOME}/support`, { method: 'POST', body, headers }), env), mail };
};
test('a good message is one email, and a reply goes to its writer', async () => {
  const r = await go();
  assert.equal(r.sent, true); assert.equal(r.mail.length, 1);
  assert.equal(r.mail[0].to, 'to@example.org'); assert.equal(r.mail[0].replyTo, 'ann@example.com'); assert.match(r.mail[0].text, /Hello\nthere/);
});
test('nobody can add headers or recipients', async () => {
  const { mail } = await go({ name: 'A\r\nBcc: x@example.com', to: 'x@example.com', MAIL_TO: 'x@example.com' });
  assert.doesNotMatch(mail[0].subject, /[\r\n]/); assert.equal(mail[0].to, 'to@example.org');
  for (const email of ['a@b.com,c@d.com', 'a@b.com\r\nBcc: c@d.com', 'x', '<a@b.com>', '']) { const r = await go({ email }); assert.equal(r.status, 422, email); assert.equal(r.mail.length, 0); }
});
test('empty and very long messages are not sent', async () => {
  assert.equal((await go({ message: ' ' })).status, 422);
  assert.equal((await go({ message: 'a'.repeat(5001) })).status, 422);
  assert.equal((await go({ message: 'a'.repeat(70000) })).status, 413);
});
test('a bot, another website and a flood send nothing', async () => {
  for (const r of [await go({ website: 'x' }), await go({}, { origin: 'https://example.net' }), await go({}, { limit: false })]) assert.equal(r.mail.length, 0);
});
test('if the email fails, it says so and gives the message back', async () => {
  const r = await go({}, { broken: true });
  assert.equal(r.status, 502); assert.equal(r.sent, undefined); assert.equal(r.v.message, 'Hello\nthere');
});

// The form on the support page: what it accepts, and the email it becomes. It keeps no copy, and logs nothing that anyone wrote.
// Who the email is from and to are the Worker's secrets MAIL_FROM and MAIL_TO, since this repository is public.
const MOST = 5000;
const line = (v, max) => String(v ?? '').replace(/[\p{Cc}\p{Cf}\u2028\u2029]+/gu, ' ').trim().slice(0, max);

export function read(form) {
  const v = { name: line(form.get('name'), 100), email: line(form.get('email'), 254), message: String(form.get('message') ?? '').replace(/\r\n?/g, '\n').trim() };
  const errors = {};
  if (!v.message) errors.message = 'Write a message before you post it.';
  else if (v.message.length > MOST) errors.message = `Your message is ${v.message.length.toLocaleString('en-GB')} characters. Shorten it to 5,000 or fewer.`;
  if (!/^[^\s@<>,;:"()[\]\\]+@[^\s@<>,;:"()[\]\\]+\.[^\s@<>,;:"()[\]\\.]{2,}$/.test(v.email)) errors.email = 'Enter an email address, such as name@example.com, so we can reply.';
  return { v, errors, bot: !!form.get('website') };
}

export const letter = (v, env) => ({
  to: env.MAIL_TO, from: { email: env.MAIL_FROM, name: 'MoleCam support' }, replyTo: v.email,
  subject: `MoleCam support: ${v.name || v.email}`,
  text: `Name: ${v.name || '(not given)'}\nEmail: ${v.email}\n\n${v.message}\n\n--\nSent with the form at molecam.fyi/support. The address above was typed in and has not been checked.`,
});

// Gives { sent: true }, or what to put back on the page: { status, v, errors, failed }
export async function post(request, env) {
  if (request.headers.get('Origin') !== new URL(request.url).origin) return { status: 403, failed: 'Your message wasn’t sent. Please use the form on this page.' };
  // 5,000 characters never come near this, so read no more.
  if (!(Number(request.headers.get('Content-Length')) <= 65536)) return { status: 413, failed: 'Your message is too long. Shorten it to 5,000 characters or fewer.' };
  let form;
  try { form = await request.formData(); } catch { return { status: 400, failed: 'Your message didn’t arrive in one piece. Please try again.' }; }
  const { v, errors, bot } = read(form);
  if (bot) return { sent: true };  // it filled in a box that people cannot see
  if (Object.keys(errors).length) return { status: 422, v, errors, failed: 'Your message hasn’t been sent yet. Please fix what’s marked.' };
  // Cloudflare counts each address for a minute. The Worker does not keep it.
  if (!(await env.LIMIT.limit({ key: request.headers.get('CF-Connecting-IP') ?? 'none' })).success) return { status: 429, v, failed: 'That’s several messages at once, so this one wasn’t sent. Wait a minute, then post it again.' };
  try { await env.EMAIL.send(letter(v, env)); } catch (e) {
    console.error('Support message not sent', e?.code);
    return { status: 502, v, failed: 'Something broke, and your message wasn’t sent. It’s still here: try again, or email us instead.' };
  }
  return { sent: true };
}

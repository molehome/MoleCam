// Counts clicks on the website's own download button, and downloads for the Microsoft Store (store.mjs). What is kept is a number for each day, version and source: nothing about who.
const GET = /^\/get\/(\d+\.\d+\.\d+)$/;
export const wanted = path => path.match(GET)?.[1] ?? null;
export const link = version => `/get/${version}`;

// Only a click on this website: browsers say so in headers that a page cannot forge, and most bots do not send them. A browser fetching ahead is not a click.
export const clicked = request => request.method === 'GET' && request.headers.get('Sec-Fetch-Site') === 'same-origin'
  && request.headers.get('Sec-Fetch-Mode') === 'navigate' && !/prefetch|prerender/i.test(`${request.headers.get('Sec-Purpose')} ${request.headers.get('Purpose')}`);

export async function count(db, version, source, now = new Date()) {
  try {
    await db.prepare('INSERT INTO counts (date, version, source, n) VALUES (?, ?, ?, 1) ON CONFLICT (date, version, source) DO UPDATE SET n = n + 1')
      .bind(now.toISOString().slice(0, 10), version, source).run();
  } catch (e) { console.error(`Not counted: ${e.message}`); }  // the download matters more
}

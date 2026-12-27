// The moon in the sky at the top of the page is tonight's. It is worked out here, from this computer's own clock and time zone, and
// nothing is sent anywhere. Without this script, the moon is simply full.

const wave = degrees => Math.sin(degrees * Math.PI / 180);

// Where the moon is in its month, from 0 up to 360 degrees: 0 new, 90 first quarter, 180 full, 270 last quarter.
// The main terms of Meeus, "Astronomical Algorithms", chapter 48, which is good to about an hour.
export function phase(when) {
  const t = (when / 864e5 + 2440587.5 - 2451545) / 36525;
  const apart = 297.8501921 + 445267.1114034 * t, sun = 357.5291092 + 35999.0502909 * t, moon = 134.9633964 + 477198.8675055 * t;
  const p = apart + 6.289 * wave(moon) - 2.1 * wave(sun) + 1.274 * wave(2 * apart - moon) + 0.658 * wave(2 * apart) + 0.214 * wave(2 * moon) + 0.11 * wave(apart);
  return (p % 360 + 360) % 360;
}

// The lit part of a moon 100 across: the half that faces the sun, and the edge of the shadow, which is half an ellipse.
export function lit(p) {
  const c = Math.cos(p * Math.PI / 180), waxing = p < 180;
  return `M50 0A50 50 0 0 ${waxing ? 1 : 0} 50 100A${(50 * Math.abs(c)).toFixed(2)} 50 0 0 ${(c > 0) === waxing ? 0 : 1} 50 0Z`;
}

// South of the equator the moon is the other way up. The time zone says roughly where this is.
export const south = zone => /^(Australia|Antarctica)\/|\/(Auckland|Chatham|Fiji|Tongatapu|Apia|Noumea|Port_Moresby|Tahiti|Jakarta|Makassar|Johannesburg|Harare|Lusaka|Maputo|Windhoek|Gaborone|Maseru|Mbabane|Luanda|Dar_es_Salaam|Antananarivo|Mauritius|Reunion|Sao_Paulo|Bahia|Recife|Fortaleza|Cuiaba|Campo_Grande|Porto_Velho|Manaus|Montevideo|Asuncion|La_Paz|Lima|Santiago|Punta_Arenas|Stanley)$|^America\/(Argentina\/|Buenos_Aires)/.test(zone || '');

if (typeof document !== 'undefined') {
  const sky = document.querySelector('.moon'), p = phase(Date.now()), bright = (1 - Math.cos(p * Math.PI / 180)) / 2;
  if (sky) {
    sky.querySelector('.lit').setAttribute('d', lit(p));
    sky.querySelector('.glow').setAttribute('opacity', (.2 + .8 * bright).toFixed(2));
    if (south(Intl.DateTimeFormat().resolvedOptions().timeZone)) sky.querySelector('.face').setAttribute('transform', 'rotate(180 50 50)');
  }
}

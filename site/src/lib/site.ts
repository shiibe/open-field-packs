import SwupJsPlugin from '@swup/js-plugin';
import Lenis from 'lenis';
import 'lenis/dist/lenis.css';
import { play, settle as still } from '@/lib/motion';
import Swup from 'swup';

const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;
const lenis = calm ? null : new Lenis({ autoRaf: true });
const ink = '#1c1d1f';
const base = import.meta.env.BASE_URL;

let seen: IntersectionObserver | undefined;
const toc = () => {
	seen?.disconnect();
	const links = [...document.querySelectorAll<HTMLAnchorElement>('[data-toc] a')];
	if (!links.length) return;
	seen = new IntersectionObserver(
		entries => {
			for (const entry of entries) {
				if (!entry.isIntersecting) continue;
				for (const a of links)
					a.toggleAttribute('data-active', a.hash === `#${entry.target.id}`);
			}
		},
		{ rootMargin: '-30% 0px -60% 0px' },
	);
	document.querySelectorAll('[data-group]').forEach(g => seen!.observe(g));
};

const packOf = (url: string) => url.match(/manual\/([^/]+)\//)?.[1];
const page = () => document.querySelector<HTMLElement>('#swup')!;
const ease = 'cubic-bezier(.76,0,.24,1)';
const settle = 'cubic-bezier(.22,1,.36,1)';
const wipe = 640;

let ring = ink;
const onRing = () => {
	const [r, g, b] = [1, 3, 5].map(i => parseInt(ring.slice(i, i + 2), 16));
	return 0.299 * r + 0.587 * g + 0.114 * b > 170 ? ink : '#fff';
};
let dir = 1;
const shift = 24;
let staged: HTMLElement[] = [];
let stagedTops: number[] = [];

// The masked wipe: a box slides across while what it holds slides back the other way, so the colour sweeps in like a
// clip but moves only by transforms. `from` is where the box starts (1: off to the right, -1: off to the left).
const slide = (
	box: HTMLElement,
	inner: HTMLElement,
	from: number,
	to: number,
	opts: { duration: number; ease: string },
) =>
	Promise.all([
		play(
			box,
			[
				{ transform: `translateX(${from * 100}%)` },
				{ transform: `translateX(${to * 100}%)` },
			],
			opts,
		),
		play(
			inner,
			[
				{ transform: `translateX(${-from * 100}%)` },
				{ transform: `translateX(${-to * 100}%)` },
			],
			opts,
		),
	]);

const out = async (to: string) => {
	const id = packOf(to);
	if (!id) {
		await play(
			page(),
			[
				{ transform: 'translateX(0)', opacity: 1 },
				{ transform: 'translateX(8vw)', opacity: 0 },
			],
			{
				duration: 380,
				ease: 'cubic-bezier(.55,0,1,.45)',
			},
		);
		return;
	}
	const s = dir > 0 ? 1 : -1;
	const panel = document.createElement('div');
	panel.dataset.panel = '';
	panel.style.cssText = `position:fixed;inset:0;z-index:100;pointer-events:none;overflow:hidden;transform:translateX(${s * 100}%)`;
	const inner = document.createElement('div');
	inner.style.cssText = `position:absolute;inset:0;background:${ring};display:flex;align-items:flex-end;padding:0 40px 16vh;transform:translateX(${-s * 100}%)`;
	const title = document.createElement('span');
	title.textContent = id;
	title.style.cssText = `display:block;font:700 clamp(64px,14vw,200px)/.85 Allo,system-ui;letter-spacing:-.06em;color:${onRing()};opacity:0`;
	inner.append(title);
	panel.append(inner);
	document.body.append(panel);
	await Promise.all([
		slide(panel, inner, s, 0, { duration: wipe, ease }),
		play(title, [{ transform: `translateX(${30 * dir}vw)` }, { transform: 'translateX(0)' }], {
			duration: wipe,
			delay: 100,
			ease: settle,
		}),
		play(title, [{ opacity: 0 }, { opacity: 1 }], { duration: wipe * 0.6, delay: 180 }),
		play(page(), [{ transform: 'translateX(0)' }, { transform: `translateX(${-6 * dir}vw)` }], {
			duration: wipe,
			ease,
		}),
	]);
};

const toTop = () => (lenis ? lenis.scrollTo(0, { immediate: true, force: true }) : scrollTo(0, 0));

// The blocks of a manual that will show once the page is at its top are hidden as the page goes in, before it is drawn.
// It goes to the top first: the sticky column measures where it is stuck, not where it sits.
const stage = () => {
	toTop();
	const found = [
		...document.querySelectorAll<HTMLElement>('#swup aside > *, #swup aside + div > *'),
	]
		.map(el => ({ el, top: el.getBoundingClientRect().top + scrollY }))
		.filter(({ top }) => top < innerHeight);
	staged = found.map(({ el }) => el);
	stagedTops = found.map(({ top }) => top);
	for (const block of staged) {
		block.style.transform = `translateY(${shift}px)`;
		block.style.opacity = '0';
	}
};

const enter = async (to: string) => {
	const el = page();
	const panel = document.querySelector<HTMLElement>('[data-panel]');
	if (panel) {
		const incoming = staged;
		const first = Math.min(...stagedTops);
		const after = (start: number) => (i: number) =>
			start + ((stagedTops[i] - first) / innerHeight) * 360;
		Promise.all([
			play(
				incoming,
				[{ transform: `translateY(${shift}px)` }, { transform: 'translateY(0)' }],
				{
					duration: 900,
					delay: after(wipe * 0.45),
					ease: settle,
				},
			),
			play(incoming, [{ opacity: 0 }, { opacity: 1 }], {
				duration: 500,
				delay: after(wipe * 0.45),
				ease: 'cubic-bezier(.33,1,.68,1)',
			}),
		]).then(() => {
			incoming.forEach(block => block.removeAttribute('style'));
			still(...incoming);
		});
		const title = panel.firstElementChild!.firstElementChild!;
		const s = dir > 0 ? 1 : -1;
		await Promise.all([
			slide(panel, panel.firstElementChild as HTMLElement, 0, -s, { duration: wipe, ease }),
			play(
				title,
				[{ transform: 'translateX(0)' }, { transform: `translateX(${-30 * dir}vw)` }],
				{ duration: wipe, ease },
			),
			play(title, [{ opacity: 1 }, { opacity: 0 }], { duration: wipe * 0.5 }),
		]);
		panel.remove();
	} else if (!packOf(to)) {
		await play(
			el,
			[
				{ transform: 'translateX(-8vw)', opacity: 0 },
				{ transform: 'translateX(0)', opacity: 1 },
			],
			{
				duration: 540,
				ease: settle,
			},
		);
	}
	el.removeAttribute('style');
	still(el);
};

const swup = new Swup({
	containers: ['#swup'],
	animationSelector: false,
	ignoreVisit: (url, { el } = {}) => !!el?.closest('[download]') || !url.startsWith(base),
	plugins: [
		new SwupJsPlugin({
			animations: [
				{
					from: '(.*)',
					to: '(.*)',
					out: (_done, { visit }) => (calm ? Promise.resolve() : out(visit.to.url)),
					in: (_done, { visit }) => (calm ? Promise.resolve() : enter(visit.to.url)),
				},
			],
		}),
	],
});

swup.hooks.on('content:replace', visit => {
	if (calm || !visit.animation.animate) return;
	if (document.querySelector('[data-panel]')) stage();
	else if (!packOf(visit.to.url)) page().style.cssText = 'transform:translateX(-8vw);opacity:0';
});
swup.hooks.on('visit:start', visit => {
	lenis?.stop();
	dir = (visit.trigger.el as HTMLElement | undefined)?.hasAttribute('data-back') ? -1 : 1;
	const el =
		(visit.trigger.el as HTMLElement | undefined) ??
		document.querySelector<HTMLElement>(`[data-pack="${packOf(visit.to.url)}"]`);
	ring =
		el?.dataset.ring || (el && getComputedStyle(el).getPropertyValue('--ring').trim()) || ink;
});
swup.hooks.replace('scroll:top', () => {
	toTop();
	return true;
});
swup.hooks.replace('scroll:anchor', (_visit, { hash }) => {
	const el = swup.getAnchorElement(hash);
	if (!el) return false;
	lenis ? lenis.scrollTo(el) : el.scrollIntoView();
	return true;
});
swup.hooks.on('visit:end', () => lenis?.start());
swup.hooks.on('page:view', toc);
toc();

const bar = document.querySelector<HTMLElement>('[data-scrollbar]')!;
const thumb = bar.firstElementChild as HTMLElement;
const room = () => {
	const max = document.documentElement.scrollHeight - innerHeight;
	const size = Math.max(24, (bar.clientHeight * innerHeight) / (max + innerHeight));
	return { max, size, span: bar.clientHeight - size };
};
const syncBar = () => {
	const { max, size, span } = room();
	bar.hidden = max <= 0;
	thumb.style.height = `${size}px`;
	thumb.style.transform = `translateY(${max > 0 ? (span * scrollY) / max : 0}px)`;
};
const jump = (y: number) =>
	lenis ? lenis.scrollTo(y, { immediate: true, force: true }) : scrollTo(0, y);
addEventListener('scroll', syncBar, { passive: true });
addEventListener('resize', syncBar);
new ResizeObserver(syncBar).observe(document.body);
syncBar();
bar.addEventListener('pointerdown', e => {
	e.preventDefault();
	const { max, size, span } = room();
	const top = bar.getBoundingClientRect().top;
	if (e.target !== thumb) jump(((e.clientY - top - size / 2) / span) * max);
	const from = e.clientY;
	const start = scrollY;
	bar.setPointerCapture(e.pointerId);
	bar.dataset.drag = '';
	const move = (m: PointerEvent) => jump(start + ((m.clientY - from) / span) * max);
	const up = () => {
		delete bar.dataset.drag;
		bar.removeEventListener('pointermove', move);
	};
	bar.addEventListener('pointermove', move);
	bar.addEventListener('pointerup', up, { once: true });
	bar.addEventListener('pointercancel', up, { once: true });
});

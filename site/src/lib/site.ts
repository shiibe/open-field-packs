import SwupJsPlugin from '@swup/js-plugin';
import { waapi } from 'animejs';
import Lenis from 'lenis';
import 'lenis/dist/lenis.css';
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
const edge = (side: 'left' | 'right', n: number) =>
	side === 'left' ? `inset(0% 0% 0% ${n}%)` : `inset(0% ${n}% 0% 0%)`;
const shift = 24;
const blocks = () =>
	[...document.querySelectorAll<HTMLElement>('#swup aside > *, #swup aside + div > *')]
		.map(el => ({ el, top: el.getBoundingClientRect().top }))
		.filter(({ el, top }) => top < innerHeight && el.getBoundingClientRect().bottom > 0);

const out = async (to: string) => {
	const id = packOf(to);
	if (!id) {
		await waapi.animate(page(), {
			x: '8vw',
			opacity: 0,
			duration: 380,
			ease: 'cubic-bezier(.55,0,1,.45)',
		});
		return;
	}
	const panel = document.createElement('div');
	panel.dataset.panel = '';
	panel.style.cssText = `position:fixed;inset:0;z-index:100;pointer-events:none;background:${ring};clip-path:${edge(dir > 0 ? 'left' : 'right', 100)};display:flex;align-items:flex-end;padding:0 40px 16vh;overflow:hidden;will-change:clip-path`;
	const title = document.createElement('span');
	title.textContent = id;
	title.style.cssText = `display:block;font:700 clamp(64px,14vw,200px)/.85 Allo,system-ui;letter-spacing:-.06em;color:${onRing()};opacity:0`;
	panel.append(title);
	document.body.append(panel);
	await Promise.all([
		waapi.animate(panel, {
			clipPath: [edge(dir > 0 ? 'left' : 'right', 100), edge(dir > 0 ? 'left' : 'right', 0)],
			duration: wipe,
			ease,
		}),
		waapi.animate(title, {
			x: [`${30 * dir}vw`, '0vw'],
			duration: wipe,
			delay: 100,
			ease: settle,
		}),
		waapi.animate(title, { opacity: [0, 1], duration: wipe * 0.6, delay: 180, ease: 'linear' }),
		waapi.animate(page(), { x: `${-6 * dir}vw`, duration: wipe, ease }),
	]);
};

const enter = async (to: string) => {
	const el = page();
	const panel = document.querySelector<HTMLElement>('[data-panel]');
	if (panel) {
		const staged = blocks();
		const incoming = staged.map(({ el }) => el);
		const first = Math.min(...staged.map(({ top }) => top));
		const after = (start: number) => (_: unknown, i: number) =>
			start + ((staged[i].top - first) / innerHeight) * 360;
		for (const block of incoming) {
			block.style.transform = `translateY(${shift}px)`;
			block.style.opacity = '0';
		}
		Promise.all([
			waapi.animate(incoming, {
				y: [`${shift}px`, '0px'],
				duration: 900,
				delay: after(wipe * 0.45),
				ease: settle,
			}),
			waapi.animate(incoming, {
				opacity: [0, 1],
				duration: 500,
				delay: after(wipe * 0.45),
				ease: 'cubic-bezier(.33,1,.68,1)',
			}),
		]).then(() => incoming.forEach(block => block.removeAttribute('style')));
		await Promise.all([
			waapi.animate(panel, {
				clipPath: [
					edge(dir > 0 ? 'right' : 'left', 0),
					edge(dir > 0 ? 'right' : 'left', 100),
				],
				duration: wipe,
				ease,
			}),
			waapi.animate(panel.firstElementChild!, {
				x: ['0vw', `${-30 * dir}vw`],
				duration: wipe,
				ease,
			}),
			waapi.animate(panel.firstElementChild!, {
				opacity: [1, 0],
				duration: wipe * 0.5,
				ease: 'linear',
			}),
		]);
		panel.remove();
	} else if (!packOf(to)) {
		await waapi.animate(el, {
			x: ['-8vw', '0vw'],
			opacity: [0, 1],
			duration: 540,
			ease: settle,
		});
	}
	el.removeAttribute('style');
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
	if (!document.querySelector('[data-panel]') && !packOf(visit.to.url))
		page().style.cssText = 'transform:translateX(-8vw);opacity:0';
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
	lenis ? lenis.scrollTo(0, { immediate: true, force: true }) : scrollTo(0, 0);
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
const jump = (y: number) => (lenis ? lenis.scrollTo(y, { immediate: true, force: true }) : scrollTo(0, y));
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

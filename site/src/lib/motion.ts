// The browser's own animations, held at both ends, on transform and opacity only so Safari can run them on the GPU.
type Options = { duration: number; delay?: number | ((i: number) => number); ease?: string };

export const play = (
	targets: Element | Element[],
	frames: Keyframe[],
	{ duration, delay = 0, ease = 'linear' }: Options,
) =>
	Promise.all(
		[targets].flat().map((el, i) =>
			el
				.animate(frames, {
					duration,
					delay: typeof delay === 'function' ? delay(i) : delay,
					easing: ease,
					fill: 'both',
				})
				.finished.catch(() => {}),
		),
	);

// Drops every animation held on the elements, so they fall back to their own styles.
export const settle = (...targets: Element[]) =>
	targets.forEach(el => el.getAnimations().forEach(a => a.cancel()));

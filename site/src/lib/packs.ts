import fs from 'node:fs';
import path from 'node:path';
import { getCollection, type CollectionEntry } from 'astro:content';

export type Pack = CollectionEntry<'packs'> & {
	version: number;
	size: string;
	ring: string;
	tint: string;
};

const ROOT = path.resolve(process.cwd(), '..');
const tintOf = (hex: string) =>
	`#${[1, 3, 5]
		.map(i =>
			Math.round(255 - (255 - parseInt(hex.slice(i, i + 2), 16)) * 0.2)
				.toString(16)
				.padStart(2, '0'),
		)
		.join('')}`;

export const GROUPS = [
	{ kind: 'synth', id: 'synths', title: 'Synth Engines', short: 'Synths' },
	{ kind: 'effect', id: 'effects', title: 'Effects', short: 'Effects' },
	{ kind: 'sequencer', id: 'sequencers', title: 'Sequencers', short: 'Sequencers' },
] as const;

export const getPacks = async (): Promise<Pack[]> => {
	const entries = await getCollection('packs');
	const sorted = GROUPS.flatMap(g =>
		entries.filter(e => e.data.kind === g.kind).sort((a, b) => a.id.localeCompare(b.id)),
	);
	return sorted.map(entry => {
		const recipe = JSON.parse(
			fs.readFileSync(path.join(ROOT, 'packs', entry.id, 'recipe.json'), 'utf8'),
		);
		const bytes = fs.statSync(path.join(ROOT, 'site/public/packs', `${entry.id}.pack`)).size;
		return {
			...entry,
			version: recipe.version,
			size: `${(bytes / 1000).toFixed(1)} KB`,
			ring: entry.data.colour,
			tint: tintOf(entry.data.colour),
		};
	});
};

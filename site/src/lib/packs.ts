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
const RINGS = ['#e0312b', '#f2bd1f', '#1f8a4c', '#1f4fb4', '#ee6a1f', '#e0508c', '#138a8a', '#6a4bc4'];
const TINTS = ['#fbe0dc', '#fdf0cc', '#d8eedf', '#dce5f7', '#fde3d2', '#fbdde9', '#d3ecec', '#e6e0f6'];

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
	return sorted.map((entry, i) => {
		const recipe = JSON.parse(
			fs.readFileSync(path.join(ROOT, 'packs', entry.id, 'recipe.json'), 'utf8'),
		);
		const bytes = fs.statSync(path.join(ROOT, 'docs/packs', `${entry.id}.pack`)).size;
		return {
			...entry,
			version: recipe.version,
			size: `${(bytes / 1000).toFixed(1)} KB`,
			ring: RINGS[i % RINGS.length],
			tint: TINTS[i % TINTS.length],
		};
	});
};

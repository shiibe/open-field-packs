import { defineCollection } from 'astro:content';
import { glob } from 'astro/loaders';
import { z } from 'astro/zod';

const pair = z.tuple([z.string(), z.string()]);
const knob = z.union([pair, z.tuple([z.string(), z.string(), z.string()])]);

const packs = defineCollection({
	loader: glob({ pattern: '*.json', base: './src/content/packs' }),
	schema: z.object({
		kind: z.enum(['synth', 'effect', 'sequencer']),
		page: z.string(),
		colour: z.string().regex(/^#[0-9a-f]{6}$/i),
		alt: z.string(),
		blurb: z.string(),
		firmware: z.string(),
		beta: z.boolean().default(false),
		story: z.string(),
		lede: z.string(),
		where: z.string(),
		knobs: z.array(knob).length(4),
		shift: z.array(knob).length(4).optional(),
		pages: z
			.object({
				text: z.string(),
				picture: z.string(),
				alt: z.string(),
				list: z.array(
					z.object({
						name: z.string(),
						picture: z.string(),
						alt: z.string(),
						text: z.string().optional(),
						knobs: z.array(knob).min(1).max(4),
					}),
				),
			})
			.optional(),
		keys: z.array(pair).optional(),
		guide: z
			.array(
				z.union([
					z.tuple([z.string(), z.array(z.string())]),
					z.tuple([z.string(), z.array(z.string()), z.string()]),
				]),
			)
			.optional(),
		notes: z.array(z.string()).optional(),
		changelog: z.array(z.tuple([z.string(), z.array(z.string())])),
	}),
});

export const collections = { packs };

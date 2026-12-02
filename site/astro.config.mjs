import tailwindcss from '@tailwindcss/vite';
import { defineConfig } from 'astro/config';

export default defineConfig({
	site: 'https://shiibe.github.io',
	base: '/open-field-packs',
	trailingSlash: 'always',
	publicDir: '../docs',
	vite: { plugins: [tailwindcss()] },
});

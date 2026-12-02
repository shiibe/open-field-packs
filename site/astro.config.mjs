import tailwindcss from '@tailwindcss/vite';
import { defineConfig } from 'astro/config';

export default defineConfig({
	site: 'https://op1.shibe.moe',
	trailingSlash: 'always',
	vite: { plugins: [tailwindcss()] },
});

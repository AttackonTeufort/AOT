/**
 * Each page's date of last change, read from source history a few files at a
 * time. Missing history means no date: the time a file was copied (a Docker
 * build, a plain copy of the folder) is not when its content changed.
 */
export function createContentTimestampReader(
	lookup: (filePath: string) => Promise<string>,
	concurrency = 4,
) {
	const pending: Array<() => void> = [];
	let active = 0;

	return async (filePath: string): Promise<Date | null> => {
		if (active >= concurrency) {
			await new Promise<void>((resolve) => pending.push(resolve));
		} else {
			active += 1;
		}

		try {
			const timestamp = (await lookup(filePath)).trim();
			if (!timestamp) return null;
			const date = new Date(timestamp);
			return Number.isNaN(date.getTime()) ? null : date;
		} catch {
			return null;
		} finally {
			const next = pending.shift();
			if (next) next();
			else active -= 1;
		}
	};
}

"use client";

/**
 * The one full-screen viewer for pictures and video on the site, built on
 * ramka (@ramka/react).
 *
 * - <MediaViewer items> wraps the triggers of one gallery and renders the
 *   viewer. Videos play with the browser's own controls and pause on close.
 * - <MediaThumb item> is a ready trigger: the picture on the page that opens
 *   its item. Extra children (a badge, an icon) sit beside the picture.
 *
 * Tokens live in media-viewer.css (`--mv-*`). The icons are drawn here in
 * the site's own stroke style, as the rest of the page's icons are.
 */

import * as Lightbox from "@ramka/react/lightbox";
import { closeOnOutsideClick } from "@web/outside-close";
import {
	type CSSProperties,
	type ReactNode,
	type SyntheticEvent,
	useCallback,
	useState,
} from "react";

import "../styles/media-viewer.css";

export interface MediaItem {
	/** Unique within the gallery. */
	id: string;
	src: string;
	/** Real alt text. Shown as the caption only when no caption is given. */
	alt: string;
	/** Real caption text only; never invent one. */
	caption?: string;
	/** Smaller picture for the trigger and the thumbnail row. */
	thumb?: string;
	width?: number;
	height?: number;
	kind?: "image" | "video";
	/** Poster frame for a video. */
	poster?: string;
}

const LABELS = {
	close: "Close",
	previous: "Previous",
	next: "Next",
	zoomIn: "Zoom in",
	zoomOut: "Zoom out",
	imageViewer: "Image viewer",
	videoViewer: "Video viewer",
	slides: "Pictures",
	thumbnails: "Thumbnails",
	slide: "slide",
	carousel: "carousel",
};

const THUMBNAIL_MIN = 4;

/** Keeps the picture the viewer will close onto in view as the item changes,
 * so the close lands on it. The page moves under the backdrop. */
const SCROLL_TO_TRIGGER = [
	{ type: "onChange", behavior: "instant", block: "center" },
	{ type: "onOpenComplete", behavior: "instant", block: "center" },
] as const;

/** Keeps the caption off the picture: writes the bottom row's laid-out height
 * (caption, counter, thumbnails) to --mv-bottom-row on the viewer, and
 * media-viewer.css keeps that much room plus a gap under every slide, so the
 * picture shrinks to fit above a caption of any number of lines. Measured on
 * each resize, never a fixed guess. */
function measureBottomRow(row: HTMLDivElement | null) {
	const viewer = row?.parentElement;
	if (!(row && viewer)) {
		return;
	}
	const observer = new ResizeObserver(([entry]) => {
		const height = entry?.borderBoxSize[0]?.blockSize ?? row.offsetHeight;
		viewer.style.setProperty("--mv-bottom-row", `${Math.ceil(height)}px`);
	});
	observer.observe(row);
	return () => observer.disconnect();
}

function pauseVideos() {
	for (const video of document.querySelectorAll<HTMLVideoElement>(
		"[data-ramka-content] video"
	)) {
		video.pause();
	}
}

function Icon({ d }: { d: string }) {
	return (
		<svg
			aria-hidden="true"
			fill="none"
			stroke="currentColor"
			strokeLinecap="round"
			strokeLinejoin="round"
			strokeWidth="2.2"
			viewBox="0 0 24 24"
		>
			<path d={d} />
		</svg>
	);
}

const ICONS = {
	close: "M18 6 6 18M6 6l12 12",
	previous: "m15 18-6-6 6-6",
	next: "m9 18 6-6-6-6",
	zoomIn: "M11 3a8 8 0 1 0 0 16 8 8 0 0 0 0-16ZM21 21l-4.3-4.3M11 8v6M8 11h6",
	zoomOut: "M11 3a8 8 0 1 0 0 16 8 8 0 0 0 0-16ZM21 21l-4.3-4.3M8 11h6",
};

interface Size {
	width: number;
	height: number;
}

function validSize(width?: number, height?: number): Size | undefined {
	return width && height && width > 0 && height > 0 ? { height, width } : undefined;
}

/** The box ramka lays out. The stored size wins; without one, the file's own
 * size once it loads (cached images fire no load event, so the ref checks
 * `complete` too). Never a made-up shape, so a picture is never stretched. */
function useMediaSize(item: MediaItem) {
	const stored = validSize(item.width, item.height);
	const [natural, setNatural] = useState<Size | undefined>(undefined);
	const read = useCallback((img: HTMLImageElement) => {
		const found = validSize(img.naturalWidth, img.naturalHeight);
		if (found) {
			setNatural(found);
		}
	}, []);
	const imgRef = useCallback(
		(img: HTMLImageElement | null) => {
			if (!stored && img?.complete) {
				read(img);
			}
		},
		[stored, read]
	);
	return {
		imgRef,
		onImgLoad: (event: SyntheticEvent<HTMLImageElement>) => {
			if (!stored) {
				read(event.currentTarget);
			}
		},
		onVideoMeta: (event: SyntheticEvent<HTMLVideoElement>) => {
			const video = event.currentTarget;
			if (!stored) {
				setNatural(validSize(video.videoWidth, video.videoHeight));
			}
		},
		size: stored ?? natural,
	};
}

function MediaSlide({
	item,
	index,
	total,
}: {
	item: MediaItem;
	index: number;
	total: number;
}) {
	const isVideo = item.kind === "video";
	const { size, imgRef, onImgLoad, onVideoMeta } = useMediaSize(item);
	const media = isVideo ? (
		<Lightbox.Media className="mv-media" height={size?.height} width={size?.width}>
			{/* biome-ignore lint/a11y/useMediaCaption: the site's videos have no spoken words */}
			<video
				controls
				height={size?.height}
				onLoadedMetadata={onVideoMeta}
				playsInline
				poster={item.poster}
				preload="metadata"
				src={item.src}
				width={size?.width}
			/>
		</Lightbox.Media>
	) : (
		<Lightbox.Media className="mv-media" height={size?.height} width={size?.width}>
			{/* biome-ignore lint/performance/noImgElement: the viewer needs the plain img for zoom and the morph */}
			<img
				alt={item.alt}
				draggable={false}
				height={size?.height}
				onLoad={onImgLoad}
				ref={imgRef}
				src={item.src}
				width={size?.width}
			/>
		</Lightbox.Media>
	);

	return (
		<Lightbox.Slide className="mv-slide">
			<Lightbox.Item
				aria-label={`${index + 1} of ${total}`}
				aria-roledescription={LABELS.slide}
				caption={item.caption || item.alt || undefined}
				index={index}
				itemId={item.id}
			>
				{isVideo ? (
					<div className="mv-video-box">{media}</div>
				) : (
					<Lightbox.Zoom>{media}</Lightbox.Zoom>
				)}
			</Lightbox.Item>
		</Lightbox.Slide>
	);
}

export function MediaViewer({
	items,
	children,
}: {
	items: MediaItem[];
	children: ReactNode;
}) {
	const [handle] = useState(() => Lightbox.createHandle());
	const [outsideClose] = useState(() => closeOnOutsideClick(handle));
	const many = items.length > 1;
	const hasImage = items.some((item) => item.kind !== "video");

	if (items.length === 0) {
		return <>{children}</>;
	}

	return (
		<Lightbox.Root
			handle={handle}
			onBeforeClose={pauseVideos}
			onValueChange={pauseVideos}
			scrollTriggerIntoView={[...SCROLL_TO_TRIGGER]}
			viewTransition="snappy"
		>
			{children}
			<Lightbox.Portal className="mv-portal">
				<Lightbox.Backdrop className="mv-backdrop" />
				<Lightbox.Content
					aria-label={hasImage ? LABELS.imageViewer : LABELS.videoViewer}
					className="mv-content"
					data-many={many || undefined}
					{...outsideClose}
				>
					<div className="mv-top mv-chrome">
						{hasImage ? (
							<>
								<Lightbox.ZoomOut aria-label={LABELS.zoomOut} className="mv-control">
									<Icon d={ICONS.zoomOut} />
								</Lightbox.ZoomOut>
								<Lightbox.ZoomIn aria-label={LABELS.zoomIn} className="mv-control">
									<Icon d={ICONS.zoomIn} />
								</Lightbox.ZoomIn>
							</>
						) : null}
						<Lightbox.Close aria-label={LABELS.close} className="mv-control">
							<Icon d={ICONS.close} />
						</Lightbox.Close>
					</div>

					<Lightbox.Slides
						aria-label={LABELS.slides}
						aria-roledescription={LABELS.carousel}
						className="mv-slides"
					>
						{items.map((item, index) => (
							<MediaSlide
								index={index}
								item={item}
								key={item.id}
								total={items.length}
							/>
						))}
					</Lightbox.Slides>

					{many ? (
						<>
							<Lightbox.Previous
								aria-label={LABELS.previous}
								className="mv-control mv-nav mv-prev mv-chrome"
							>
								<Icon d={ICONS.previous} />
							</Lightbox.Previous>
							<Lightbox.Next
								aria-label={LABELS.next}
								className="mv-control mv-nav mv-next mv-chrome"
							>
								<Icon d={ICONS.next} />
							</Lightbox.Next>
						</>
					) : null}

					<div className="mv-bottom mv-chrome" ref={measureBottomRow}>
						<Lightbox.Caption className="mv-caption" />
						{many ? (
							<Lightbox.Counter className="mv-counter">
								{({ current, total }) => `${current} of ${total}`}
							</Lightbox.Counter>
						) : null}
						{items.length >= THUMBNAIL_MIN ? (
							<Lightbox.ThumbnailGroup
								aria-label={LABELS.thumbnails}
								className="mv-thumbs"
							>
								{items.map((item, index) => (
									<Lightbox.Thumbnail
										aria-label={`${item.alt} (${index + 1} of ${items.length})`}
										className="mv-thumb"
										index={index}
										key={item.id}
									>
										{/* biome-ignore lint/performance/noImgElement: a small thumbnail */}
										<img
											alt=""
											draggable={false}
											src={item.thumb ?? item.poster ?? item.src}
										/>
									</Lightbox.Thumbnail>
								))}
							</Lightbox.ThumbnailGroup>
						) : null}
					</div>
				</Lightbox.Content>
			</Lightbox.Portal>
		</Lightbox.Root>
	);
}

/** The picture on the page that opens its item in the enclosing MediaViewer. */
export function MediaThumb({
	item,
	className,
	imgClassName,
	imgStyle,
	label,
	sizes,
	srcSet,
	children,
}: {
	item: MediaItem;
	className?: string;
	imgClassName?: string;
	imgStyle?: CSSProperties;
	/** The picture in more sizes (an img srcset) and how wide it shows, so a
	 * phone takes a small file and a wide screen the full one. */
	srcSet?: string;
	sizes?: string;
	/** Accessible name when the picture's alt is not enough. */
	label?: string;
	/** Shown beside the picture inside the trigger, e.g. an expand icon. */
	children?: ReactNode;
}) {
	return (
		<Lightbox.Trigger
			aria-label={label}
			className={className ? `mv-trigger ${className}` : "mv-trigger"}
			itemId={item.id}
		>
			{({ imageRef }) => (
				<>
					{/* biome-ignore lint/performance/noImgElement: the morph needs the plain img */}
					<img
						alt={item.alt}
						className={imgClassName}
						decoding="async"
						draggable={false}
						height={item.height}
						loading="lazy"
						ref={imageRef}
						sizes={srcSet ? sizes : undefined}
						src={
							item.kind === "video"
								? (item.poster ?? item.thumb ?? item.src)
								: (item.thumb ?? item.src)
						}
						srcSet={item.kind === "video" ? undefined : srcSet}
						style={imgStyle}
						width={item.width}
					/>
					{children}
				</>
			)}
		</Lightbox.Trigger>
	);
}

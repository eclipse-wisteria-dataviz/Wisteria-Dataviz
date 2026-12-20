# Old-timey / sepia printed look on an image.
oldTimey <- function(image)
  {
  im <-
    if (inherits(image, "magick-image"))
      {
      image
      }
    else
      {
      image_read(image)
      }

  im |>
    image_modulate(saturation = 80, brightness = 100) |>
    image_colorize(opacity = 30, color = "brown") |>
    image_contrast(sharpen = 1) |>
    image_noise("Gaussian") |>
    image_blur(0, 0.4)
  }

createGridCover <- function(
    image1,
    image2,
    image3,
    image4,
    outImage,
    width  = 1900,
    height = 2000,
    frame  = 20,
    gutter = 20,
    wide_frac = 0.6,
    row_frac  = 0.5,
    pad_top   = 0,
    row_shift_top    = 40,
    row_shift_bottom = 60,
    vertical_nudge   = 5,
    row_gap_extra = 40)
  {
  extra_h <- 60
  shadow_pad <- 35  # extra space for shadow overflow
  pad_bottom <- extra_h + shadow_pad

  # horizontal breathing room for row shifts
  side_pad <- max(row_shift_top, row_shift_bottom) + shadow_pad

  # expanded canvas
  canvas <- magick::image_blank(
    width  = width + 2 * side_pad,
    height = height + pad_top + pad_bottom)

  # inner drawable area
  inner_w <- width  - 2 * frame
  inner_h <- height - 2 * frame
  v_gutter <- gutter + row_gap_extra

  frame_x <- frame + side_pad

  top_h    <- round((inner_h - v_gutter) * row_frac)
  bottom_h <- inner_h - v_gutter - top_h

  wide_w   <- round((inner_w - gutter) * wide_frac)
  narrow_w <- inner_w - gutter - wide_w

  # read + fit helper
  fit <- function(x, w, h)
    {
    im <- if (inherits(x, "magick-image")) x else magick::image_read(x)
    im |>
      magick::image_resize(glue::glue("{w}x{h}^")) |>
      magick::image_crop(glue::glue("{w}x{h}+0+0"), gravity = "west")
    }

  # tiles (mirrored tall ones) with drop shadows
  i1 <- fit(image1, wide_w,   top_h) |>
    magick::image_border("gray50", "1x1") |>
    magick::image_shadow()
  i2 <- fit(image2, narrow_w, top_h    + extra_h) |>
    magick::image_border("gray50", "1x1") |>
    magick::image_shadow()
  i3 <- fit(image3, narrow_w, bottom_h + extra_h) |>
    magick::image_border("gray50", "1x1") |>
    magick::image_shadow()
  i4 <- fit(image4, wide_w,   bottom_h) |>
    magick::image_border("gray50", "1x1") |>
    magick::image_shadow()

  # vertical offsets
  y_top        <- frame + pad_top + vertical_nudge
  y_top_i2     <- y_top - extra_h   # grow upward
  y_bottom     <- frame + pad_top + top_h + v_gutter - vertical_nudge
  # i3 grows downward, so no adjustment

  # horizontal offsets
  x1_left  <- frame_x - row_shift_top
  x1_right <- frame_x + wide_w + gutter - row_shift_top
 
  x2_left  <- frame_x + row_shift_bottom
  x2_right <- frame_x + narrow_w + gutter + row_shift_bottom

  # composite
  cover <- canvas |>
    # row 1
    magick::image_composite(i1,
                            offset = glue::glue("+{x1_left}+{y_top}"),
                            operator = "DstOver") |>
    magick::image_composite(i2,
                            offset = glue::glue("+{x1_right}+{y_top_i2}"),
                            operator = "DstOver") |>

    # row 2
    magick::image_composite(i3,
                            offset = glue::glue("+{x2_left}+{y_bottom}"),
                            operator = "DstOver") |>
    magick::image_composite(i4,
                            offset = glue::glue("+{x2_right}+{y_bottom}"),
                            operator = "DstOver") |>

    magick::image_convert(format = "png", depth = 8)

  magick::image_write(cover, outImage)
  }

# Make an image look like a Polaroid.
createPolaroid <- function(image,
                           caption = "Polaroid",
                           rotate = 3,
                           font_candidates = NULL)
  {
  # default handwritten candidates
  if (is.null(font_candidates))
    {
    font_candidates <- c(
      "Ink Free",
      "Gabriola",
      "Segoe Script",
      "Lucida Handwriting",
      "Bradley Hand",
      "Chalkboard",
      "Snell Roundhand")
    }

  matchedFont <- font_candidates[font_candidates %in% magick_fonts()$family]

  captionFont <- "sans"
  if (length(matchedFont) > 0)
    {
    captionFont <- matchedFont[1]
    message(str_glue("✔ Using font family {captionFont} for Polaroid effect."))
    }
  else
    {
    message("⚠ No magick-compatible handwritten font found; falling back to 'sans' for Polaroid effect.")
    }

  # if a path, load it as an image
  if (!inherits(image, "magick-image")) image <- image_read(image)
  info <- image_info(image)
  w <- info$width
  h <- info$height

  # borders (proportional)
  sideBorder  <- round(w * 0.03)
  topBorder   <- round(h * 0.02)
  bottomExtra <- round(h * 0.15)

  # caption sizing/offsets (proportional)
  fontSize <- round(w * 0.05)           # 5% of width
  xOffset  <- round(w * 0.10)           # offset from left inside white border
  yOffset  <- round(bottomExtra * 0.6)  # lifted into bottom border

  # render the Polaroid
  image %>%
    image_border("white", geometry = str_glue("{sideBorder}x{topBorder}")) %>%
    image_extent(
      geometry = str_glue("{w + 2*sideBorder}x{h + topBorder + sideBorder + bottomExtra}"),
      gravity = "north",
      color = "white") %>%
    image_border("gray40", "2x2") %>%
    image_shadow() %>%
    # add a caption
    image_annotate(
      text     = caption,
      font     = captionFont,
      size     = fontSize,
      color    = "black",
      gravity  = "southwest",
      location = str_glue("+{xOffset}+{yOffset}")) %>%
    # rotate
    image_rotate(rotate)
  }

# Make an image look like a picture taped to a wall.
createTapedPicture <- function(image,
                               rotate = -2,
                               tapeColor = "#E3B54A",
                               tapeOpacity = 0.85,
                               tapeAngle = -4)
  {
  # if a path, load it as an image
  if (!inherits(image, "magick-image")) image <- image_read(image)
  info <- image_info(image)
  w <- info$width
  h <- info$height

  # border and tape sizing (proportional)
  border <- round(w * 0.015)
  tapeW  <- round(w * 0.30)
  tapeH  <- max(round(h * 0.08), 20)

  # strip of worn tape, tilted
  tape <- makeOldTape(tapeW, tapeH, tapeAngle, tapeColor, tapeOpacity)

  # room above the picture for the upper half of the tape
  tapePad <- ceiling(image_info(tape)$height / 2)
  picW <- w + 2 * border
  picH <- h + 2 * border

  # the framed picture, without tape
  framed <- image %>%
    image_border("white", geometry = str_glue("{border}x{border}")) %>%
    image_background("none") %>%
    image_extent(
      geometry = str_glue("{picW}x{picH + tapePad}"),
      gravity = "south",
      color = "none")

  # tape straddles the top edge
  taped <- framed %>%
    image_composite(tape, operator = "over", gravity = "north")

  # only the picture casts a shadow, then the taped picture goes over it
  shadowOffset <- "+20+20"
  framed %>%
    image_shadow(offset = shadowOffset) %>%
    image_composite(taped, operator = "over", offset = shadowOffset) %>%
    # rotate
    image_background("none") %>%
    image_rotate(rotate)
  }

# Strip of old, worn tape with an uneven fade, grit, and torn ends, tilted by angle.
makeOldTape <- function(tapeW, tapeH, angle, tapeColor = "#E3B54A", tapeOpacity = 0.85)
  {
  xs <- matrix(seq_len(tapeW), nrow = tapeH, ncol = tapeW, byrow = TRUE)
  ys <- matrix(seq_len(tapeH), nrow = tapeH, ncol = tapeW)

  # soft random blotches, scaled to 0-1
  makeBlotches <- function(blotchCount)
    {
    field <- matrix(0, nrow = tapeH, ncol = tapeW)
    for (i in seq_len(blotchCount))
      {
      centerX <- runif(1, 0, tapeW)
      centerY <- runif(1, 0, tapeH)
      spreadX <- runif(1, 0.10, 0.30) * tapeW
      spreadY <- runif(1, 0.30, 0.80) * tapeH
      field <- field + runif(1, 0.5, 1) *
        exp(-((xs - centerX)^2 / (2 * spreadX^2) + (ys - centerY)^2 / (2 * spreadY^2)))
      }
    field / max(field)
    }

  # jagged edge profile: how far each row is cut in, from 0 to depth
  tornEdge <- function(len, depth)
    {
    cuts <- numeric(len)
    cuts[1] <- sample(0:depth, 1)
    for (i in seq_len(len)[-1])
      {
      cuts[i] <- min(max(cuts[i - 1] + sample(-2:2, 1), 0), depth)
      }
    cuts
    }

  # darker stains, plus fine grit and a sprinkling of dark specks
  shade <- 1 - 0.20 * makeBlotches(5) + rnorm(tapeW * tapeH, sd = 0.04)
  specks <- runif(tapeW * tapeH) < 0.008
  shade[specks] <- shade[specks] * 0.55
  shade <- pmin(pmax(shade, 0), 1)

  # torn ends, with the long edges left straight
  endDepth <- max(round(tapeH * 0.20), 3)
  leftCut  <- tornEdge(tapeH, endDepth)
  rightCut <- tornEdge(tapeH, endDepth)
  intact <- (xs > leftCut) & (xs <= tapeW - rightCut)

  # uneven fade where the adhesive has worn away
  alpha <- intact * tapeOpacity * (1 - 0.45 * makeBlotches(5))

  baseColor <- grDevices::col2rgb(tapeColor)[, 1] / 255
  pixels <- array(0, dim = c(tapeH, tapeW, 4))
  for (channel in 1:3)
    {
    pixels[, , channel] <- baseColor[channel] * shade
    }
  pixels[, , 4] <- alpha

  image_read(grDevices::as.raster(pixels)) %>%
    image_blur(0, 0.4) %>%
    image_background("none") %>%
    image_rotate(angle)
  }

# Make an image look like a picture taped to a wall at its four corners.
createCornerTapedPicture <- function(image,
                                     rotate = -2,
                                     tapeColor = "#E3B54A",
                                     tapeOpacity = 0.85)
  {
  # if a path, load it as an image
  if (!inherits(image, "magick-image")) image <- image_read(image)
  info <- image_info(image)
  w <- info$width
  h <- info$height

  # border and tape sizing (proportional)
  border <- round(w * 0.015)
  tapeW  <- round(min(w, h) * 0.25)
  tapeH  <- max(round(min(w, h) * 0.07), 20)

  # a separate piece of worn tape for each corner, angled across it
  makeTape <- function(angle) makeOldTape(tapeW, tapeH, angle, tapeColor, tapeOpacity)
  tapeTopLeft     <- makeTape(-45) # "/" direction
  tapeTopRight    <- makeTape(45)  # "\" direction
  tapeBottomLeft  <- makeTape(45)
  tapeBottomRight <- makeTape(-45)

  # room around the picture for the outer half of each strip,
  # so that each strip is centered on its corner
  tapePad <- round(image_info(tapeTopLeft)$width / 2)
  picW <- w + 2 * border
  picH <- h + 2 * border

  # the framed picture, without tape
  framed <- image %>%
    image_border("white", geometry = str_glue("{border}x{border}")) %>%
    image_background("none") %>%
    image_extent(
      geometry = str_glue("{picW + 2 * tapePad}x{picH + 2 * tapePad}"),
      gravity = "center",
      color = "none")

  # tape across each corner
  taped <- framed %>%
    image_composite(tapeTopLeft,     operator = "over", gravity = "northwest") %>%
    image_composite(tapeTopRight,    operator = "over", gravity = "northeast") %>%
    image_composite(tapeBottomLeft,  operator = "over", gravity = "southwest") %>%
    image_composite(tapeBottomRight, operator = "over", gravity = "southeast")

  # only the picture casts a shadow, then the taped picture goes over it
  shadowOffset <- "+20+20"
  framed %>%
    image_shadow(offset = shadowOffset) %>%
    image_composite(taped, operator = "over", offset = shadowOffset) %>%
    # rotate
    image_background("none") %>%
    image_rotate(rotate)
  }

# Creates a collage from a set of images for a manual cover.
# If captions contains three values, then the images will be displays as Polaroids
# with those captions.
createPolaroidCover <- function(image1, image2, image3, outImage, captions = c())
  {
  imageLeft <- image_read(image1) %>%
    image_scale(geometry_area(1200))

  if (length(captions) >= 3)
    {
    imageLeft %<>% createPolaroid(caption = captions[1], rotate = 3)
    }

  imageRight <- image_read(image2) %>%
    image_scale(geometry_area(1000))

  if (length(captions) >= 3)
    {
    imageRight %<>% createPolaroid(caption = captions[2], rotate = 5)
    }

  imageBottom <- image_read(image3) %>%
    image_scale(geometry_area(1000))

  if (length(captions) >= 3)
    {
    imageBottom %<>% createPolaroid(caption = captions[3], rotate = -5)
    }

  manualCover <- magick::image_blank(width = 1913, height = 2200) %>%
    image_composite(imageRight, offset = "+750+500", operator = "DstOver") %>%
    image_composite(imageLeft %>% image_rotate(3), offset = "+50+325", operator = "DstOver") %>%
    image_composite(imageBottom, offset = "+250+1100", operator = "DstOver") %>%
    image_convert(depth = 8, format = "png")

  magick::image_write(manualCover, path = outImage)
  }

# Creates a collage from a set of images for a manual cover, with the images taped up.
# The first and last images are taped at their corners (top-left and bottom of the cover),
# and the second image is held up by one piece of tape in the middle, overlapping the others.
createTapedCover <- function(image1, image2, image3, outImage)
  {
  imageTop <- image_read(image1) %>%
    image_scale(geometry_area(1100)) %>%
    createCornerTapedPicture(rotate = -3)

  imageMiddle <- image_read(image2) %>%
    image_scale(geometry_area(1100)) %>%
    createTapedPicture(rotate = 3)

  imageBottom <- image_read(image3) %>%
    image_scale(geometry_area(1100)) %>%
    createCornerTapedPicture(rotate = -2)

  # scales an image down to fit inside a box (x, y, width, height) on the cover,
  # then places it centered in that box
  placeInBox <- function(cover, image, box)
    {
    fitted <- image_scale(image, geometry_size_pixels(box[3], box[4]))
    info <- image_info(fitted)
    xPos <- box[1] + round((box[3] - info$width) / 2)
    yPos <- box[2] + round((box[4] - info$height) / 2)
    image_composite(cover, fitted, offset = str_glue("+{xPos}+{yPos}"), operator = "DstOver")
    }

  # overlapping boxes: top-left, middle-right, and bottom-left,
  # with a margin around the edges of the cover
  coverW <- 2125
  coverH <- 1800
  margin <- 40
  boxW <- 1100
  boxH <- 820
  boxTop    <- c(margin + 120, margin, boxW, boxH)
  boxMiddle <- c(coverW - margin - boxW, round((coverH - boxH) / 2), boxW, boxH)
  boxBottom <- c(margin, coverH - margin - boxH, boxW, boxH)

  # DstOver places each image beneath what is already there,
  # so the middle image is composited first to sit on top
  manualCover <- magick::image_blank(width = coverW, height = coverH) %>%
    placeInBox(imageMiddle, boxMiddle) %>%
    placeInBox(imageTop, boxTop) %>%
    placeInBox(imageBottom, boxBottom) %>%
    image_convert(depth = 8, format = "png")

  magick::image_write(manualCover, path = outImage)
  }

function protect_enum(tbl)
  return setmetatable ({},
    {
    __index = tbl,  -- read access gets original table item
    __newindex = function (t, n, v)
       error ("attempting to change constant " ..
             tostring (n) .. " to " .. tostring (v), 2)
      end -- __newindex
    })

end -- function protect_table

-- The following values are available for cropping a screenshot of a project.
ProjectScreenshotCropMode =
  {
  NoCrop = 0,                   -- Do not crop the screenshot.
  CropToSidebarBottom = 1,      -- Crop the screenshot to the bottom of the sidebar's last item.
  CropToSidebarSelectedItem = 2 -- Crop the screenshot to the bottom of the sidebar's selected item.
  }

ProjectScreenshotCropMode = protect_enum(ProjectScreenshotCropMode)

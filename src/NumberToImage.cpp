/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2014 James Packer

     This program is free software; you can redistribute it and/or modify
     it under the terms of the GNU General Public License version 2 as
     published by the Free Software Foundation

     This program is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY Or FITNESS For A PARTICULAR PURPOSE.  See the
     GNU General Public License For more details.

     You should have received a copy of the GNU General Public License along
     with this program; if not, write to the Free Software Foundation, Inc.,
     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#include "NumberToImage.hpp"
#include <array>

//using namespace irr;

namespace NumberToImage
{

    const irr::u32 PADDING_PX = 1;
    const irr::video::SColor BG_COLOUR = irr::video::SColor(0,0,0,0);

    namespace
    {
        irr::video::IVideoDriver* cachedDriver = 0;
        std::array<irr::video::IImage*, 10> cachedDigits = {{0,0,0,0,0,0,0,0,0,0}};
        std::array<bool, 10> digitAttempted = {{false,false,false,false,false,false,false,false,false,false}};
    }

    void clearCache()
    {
        for (irr::u32 d = 0; d < 10; ++d) {
            if (cachedDigits[d]) {
                cachedDigits[d]->drop();
                cachedDigits[d] = 0;
            }
            digitAttempted[d] = false;
        }
        cachedDriver = 0;
    }

    irr::video::IImage* getImage(irr::u32 number, irr::f32 brilliance, irr::IrrlichtDevice* dev)
    {
        if (!dev) {
            return 0;
        }
        irr::video::IVideoDriver* driver = dev->getVideoDriver();
        if (!driver) {
            return 0;
        }

        // Cache digit images ('0'..'9') per video driver to avoid per-frame disk I/O and PNG decoding.
        if (cachedDriver != driver) {
            clearCache();
            cachedDriver = driver;
        }

        irr::core::stringc numberString = irr::core::stringc(number);
        const irr::u32 length = numberString.size();

        if (length > 0 && length <= 16) {
            irr::video::IImage* numberImages[16];
            irr::u32 overallWidth = 0;
            irr::u32 maxHeight = 0;

            for (irr::u32 character = 0; character < length; character++) {
                char thisChar = numberString.c_str()[character];
                irr::video::IImage* digitImg = 0;

                if (thisChar >= '0' && thisChar <= '9') {
                    irr::u32 digitIdx = static_cast<irr::u32>(thisChar - '0');
                    if (!digitAttempted[digitIdx]) {
                        irr::io::path imagePath = "media/Char";
                        imagePath.append(thisChar);
                        imagePath += ".png";
                        cachedDigits[digitIdx] = driver->createImageFromFile(imagePath);
                        digitAttempted[digitIdx] = true;
                    }
                    digitImg = cachedDigits[digitIdx];
                }

                numberImages[character] = digitImg;
                if (digitImg) {
                    const irr::core::dimension2d<irr::u32>& dim = digitImg->getDimension();
                    overallWidth += dim.Width + PADDING_PX;
                    if (dim.Height > maxHeight) {
                        maxHeight = dim.Height;
                    }
                }
            }

            if (overallWidth > 0) {
                irr::video::IImage* numberImage = driver->createImage(irr::video::ECF_A8R8G8B8, irr::core::dimension2d<irr::u32>(overallWidth, maxHeight));
                if (!numberImage) {
                    return 0;
                }

                numberImage->fill(BG_COLOUR); //Transparent
                irr::u32 nextXStart = 0;
                const irr::u8 br = static_cast<irr::u8>(255 * brilliance);
                const irr::video::SColor tint(255, br, br, br);

                for (irr::u32 character = 0; character < length; character++) {
                    if (numberImages[character]) {
                        const irr::core::dimension2d<irr::u32>& dim = numberImages[character]->getDimension();
                        irr::core::rect<irr::s32> sourceRect(0, 0, dim.Width, dim.Height);
                        numberImages[character]->copyToWithAlpha(numberImage, irr::core::vector2d<irr::s32>(nextXStart, 0), sourceRect, tint);
                        nextXStart += dim.Width + PADDING_PX;
                    }
                }
                return numberImage;
            } else {
                return 0;
            }

        } else {
            return 0;
        }
    }

}


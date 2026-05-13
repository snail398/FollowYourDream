@echo off

IF NOT EXIST ..\..\build mkdir ..\..\build
pushd ..\..\build
del *.pdb > NUL 2> NUL
echo WAITING FOR PDB > lock.tmp
cl -MTd -nologo -Gm- -GR- -EHa- -Od -Oi -WX -W4 -wd4100 -wd4189 -wd4201 -wd4505 -DPROJECT_INTERNAL=1 -DPROJECT_SLOW=1 -FC -Z7  ..\FollowYourDreamProject\source\fydp.cpp -Fmfydp.map -LD /link /PDB:fydp_%random%.pdb  /EXPORT:GameGetSoundSamples /EXPORT:GameUpdateAndRender
del lock.tmp
cl -MTd -nologo -Gm- -GR- -EHa- -Od -Oi -WX -W4 -wd4100 -wd4189 -wd4201 -wd4505 -DPROJECT_INTERNAL=1 -DPROJECT_SLOW=1 -FC -Z7  ..\FollowYourDreamProject\source\win32_fydp.cpp /link user32.lib gdi32.lib winmm.lib

popd
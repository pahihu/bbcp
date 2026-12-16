hdiutil create \
  -volname "BlackBox" \
  -srcfolder "$PWD/BlackBox.app" \
  -ov \
  -format UDZO \
  "$PWD/BlackBox.dmg"

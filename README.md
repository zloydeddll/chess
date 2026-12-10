# CHESS - ��室�� �嬠�� ��� DayZ

�������� ����� ࠧ��頥��� �� ஢��� �����孮��. ��� ��ப� �������� ���� � ࠧ��� ��஭ � 室�� ���� ������� �� 3D-��᪥. �ࠢ�� ������ ��� - ��室 �� ���⨨. ������ ���. ��� ����� ����� ��� ��⮢��� ᯠ��� - `FC_Kit`.

![������� CHESS](workshop/preview_512.jpg)

## ���ઠ

1. �������� WorkDrive `P:` � DayZ Tools � �믮���� **Extract Game Data**, �᫨ ������� ����� ��� �� �ᯠ������.
2. ������� `tools/copy_to_p.bat`. ������ ������ `P:\FieldChess\config.cpp`.
3. ������ ����ன�� � **Addon Builder**.

| ���� | ���祭�� |
|---|---|
| Addon source directory | `P:\FieldChess` |
| Destination directory | ��᮫��� ���� � ����� ᡮન `@FieldChess\Addons` |
| Project folder | `P:\` |
| Addon prefix | `FieldChess` |
| Binarize | ������� ��� ५����� ᡮન |
| List of files to copy directly | �������� `*.paa` � `*.c` � �������騬 ��᪠� |

4. ������ **Pack**. �������� `-mod=@FieldChess` �� �ࢥ� � �������. �஢���� ����� ��� `-filePatching` ��। �㡫���樥�.
5. �᫨ �ࢥ� �஢���� ������, ������� PBO �१ **DS Utils** ��� � Addon Builder. ���� `.bisign` ���� �冷� � PBO, �㡫��� `.bikey` - � `keys` �ࢥ�. �ਢ��� `.biprivatekey` ������� � ����.

`source/build_pbo.py` 㯠���뢠�� ��⮢� PBO ��� ����ਧ�樨. ��� �㡫���樨 �ᯮ���� ५����� ᡮ�� ���. ����㧪� � ����� � ���� �����⠬� ��� �।�⮨� �஢����.

## �������� � �������

��⮢� PAA ����� � `FieldChess/data`. ��᪠, ᫮����� ����� � ��客�� ��ॢ� �ᯮ����� ����� **512?512**. �������� 䨣��, ���㭨 � ���ᢥ⪨ - **128?128**. ��᫥ �ࠢ�� TGA � `source/textures` ������� `tools/convert_textures.bat`, ��⥬ `tools/copy_to_p.bat` � Pack. ��� �ࠢ�� TGA 蠣 �������樨 �ய�᪠����.

������ `workshop/preview.jpg` (**1024?1024**) ��� Preview Image � DayZ Publisher. `workshop/preview_512.jpg` (**512?512**) - 㬥��襭��� �����.

#include "i18n.h"
#include "settings.h"

const wchar_t* const kLangCodes[LANG_COUNT] = {L"AZ", L"EN", L"RU", L"UA", L"RO"};

// Rows follow enum Str; columns: AZ, EN, RU, UA, RO
static const wchar_t* const kText[][LANG_COUNT] = {
    // S_TRAY_TIP
    {L"Şaxta: ekranınızda qar", L"Şaxta: snow on your screen", L"Şaxta: снег на экране", L"Şaxta: сніг на екрані",
     L"Şaxta: zăpadă pe ecran"},
    // S_WELCOME_TITLE
    {L"Şaxta işə düşdü ❄", L"Şaxta is running ❄", L"Şaxta запущен ❄", L"Şaxta запущено ❄", L"Şaxta rulează ❄"},
    // S_WELCOME_TEXT
    {L"Qar dənəsi tray-dədir. Qış menyusunu açmaq üçün üstünə klikləyin.",
     L"The snowflake lives in the tray. Click it anytime to open the winter menu.",
     L"Снежинка в трее. Нажмите на неё, чтобы открыть зимнее меню.",
     L"Сніжинка в треї. Натисніть на неї, щоб відкрити зимове меню.",
     L"Fulgul stă în zona de notificare. Apasă pe el pentru meniul de iarnă."},
    // S_SETTINGS_TITLE
    {L"Şaxta", L"Şaxta", L"Şaxta", L"Şaxta", L"Şaxta"},
    // S_SUBTITLE
    {L"Masaüstünüz üçün şaxtalı qış atmosferi", L"Holiday snow, drifts and blizzards right on your desktop",
     L"Новогодний снег, сугробы и метель прямо на рабочем столе",
     L"Новорічний сніг, замети та хуртовина просто на робочому столі",
     L"Zăpadă de sărbători, troiene și viscol direct pe desktop"},
    // S_CARD_SNOWFALL
    {L"Qar yağışı", L"Snowfall", L"Снегопад", L"Снігопад", L"Ninsoare"},
    // S_MODE_TOP
    {L"Pəncərə üstü", L"Over windows", L"Поверх окон", L"Поверх вікон", L"Peste ferestre"},
    // S_MODE_BEHIND
    {L"Pəncərə arxası", L"Behind windows", L"За окнами", L"За вікнами", L"Sub ferestre"},
    // S_PRESET_LIGHT .. S_PRESET_BLIZZARD
    {L"Yüngül", L"Light", L"Лёгкий", L"Легкий", L"Ușoară"},
    {L"Normal", L"Normal", L"Обычный", L"Звичайний", L"Normală"},
    {L"Güclü", L"Heavy", L"Сильный", L"Сильний", L"Puternică"},
    {L"Çovğun", L"Blizzard", L"Метель", L"Хуртовина", L"Viscol"},
    // S_INTENSITY .. S_FLAKE_SIZE
    {L"Sıxlıq", L"Intensity", L"Интенсивность", L"Інтенсивність", L"Intensitate"},
    {L"Düşmə sürəti", L"Fall speed", L"Скорость падения", L"Швидкість падіння", L"Viteza căderii"},
    {L"Külək bucağı", L"Wind angle", L"Угол ветра", L"Кут вітру", L"Unghiul vântului"},
    {L"Külək əsməsi", L"Wind gusts", L"Порывы ветра", L"Пориви вітру", L"Rafale de vânt"},
    {L"Qar ölçüsü", L"Flake size", L"Размер снежинок", L"Розмір сніжинок", L"Mărimea fulgilor"},
    // S_CARD_PILES .. S_SMOOTHNESS
    {L"Qar təpələri və kursor", L"Drifts and cursor", L"Сугробы и курсор", L"Замети та курсор", L"Troiene și cursor"},
    {L"Yığılma sürəti", L"Pile-up speed", L"Скорость накопления", L"Швидкість накопичення", L"Viteza acumulării"},
    {L"Taskbar üstündə", L"On the taskbar", L"У панели задач", L"Біля панелі завдань", L"Pe bara de activități"},
    {L"Pəncərələrdə", L"On windows", L"На окнах", L"На вікнах", L"Pe ferestre"},
    {L"Təpələr və dalğalar", L"Hills and bumps", L"Горки и неровности", L"Гірки та нерівності", L"Dealuri și denivelări"},
    {L"Ərimə", L"Melting", L"Таяние", L"Танення", L"Topire"},
    {L"Kursor radiusu", L"Cursor radius", L"Радиус курсора", L"Радіус курсора", L"Raza cursorului"},
    {L"Axıcılıq", L"Smoothness", L"Плавность", L"Плавність", L"Fluiditate"},
    // S_CARD_BEHAVIOR .. S_AUTOSTART
    {L"Davranış", L"Behavior", L"Поведение", L"Поведінка", L"Comportament"},
    {L"Qar aktivdir", L"Snow on", L"Снег включён", L"Сніг увімкнено", L"Zăpadă activată"},
    {L"Pəncərələrdə qar yığılsın", L"Pile snow on windows", L"Копить снег на окнах", L"Накопичувати сніг на вікнах",
     L"Adună zăpadă pe ferestre"},
    {L"Taskbar-da qar yığılsın", L"Pile snow on the taskbar", L"Копить снег на панели задач",
     L"Накопичувати сніг на панелі завдань", L"Adună zăpadă pe bara de activități"},
    {L"Kursorla qarı itələ", L"Knock snow off with the cursor", L"Сбивать снег курсором", L"Збивати сніг курсором",
     L"Dărâmă zăpada cu cursorul"},
    {L"Kristal qar dənələri", L"Crystal flakes", L"Снежинки-кристаллы", L"Сніжинки-кристали", L"Fulgi de cristal"},
    {L"Oyun və tam ekranda gizlə", L"Hide in games and fullscreen apps",
     L"Скрывать в играх и полноэкранных приложениях", L"Ховати в іграх і повноекранних програмах",
     L"Ascunde în jocuri și aplicații pe tot ecranul"},
    {L"Windows ilə başlat", L"Start with Windows", L"Запускать вместе с Windows", L"Запускати разом з Windows",
     L"Pornește odată cu Windows"},
    // S_LANGUAGE, S_SHAKE, S_DEFAULTS, S_DONE
    {L"Dil", L"Language", L"Язык", L"Мова", L"Limbă"},
    {L"Qarı silkələ", L"Shake off snow", L"Стряхнуть снег", L"Струсити сніг", L"Scutură zăpada"},
    {L"Standartlar", L"Defaults", L"По умолчанию", L"За замовчуванням", L"Implicit"},
    {L"Hazır", L"Done", L"Готово", L"Готово", L"Gata"},
    // S_MODE .. S_EXIT (tray menu)
    {L"Görünmə rejimi", L"Mode", L"Режим", L"Режим", L"Mod"},
    {L"Qarın gücü", L"Snowfall", L"Сила снегопада", L"Сила снігопаду", L"Intensitatea ninsorii"},
    {L"Axıcılıq, FPS", L"Smoothness, FPS", L"Плавность, FPS", L"Плавність, FPS", L"Fluiditate, FPS"},
    {L"Bütün qarı silkələ", L"Shake off all snow", L"Стряхнуть весь снег", L"Струсити весь сніг",
     L"Scutură toată zăpada"},
    {L"Bütün ayarlar…", L"All settings…", L"Все настройки…", L"Усі налаштування…", L"Toate setările…"},
    {L"Çıxış", L"Exit", L"Выход", L"Вихід", L"Ieșire"},
    // S_INSTALL_TITLE .. S_INSTALL_DONE
    {L"Şaxta Quraşdır", L"Install Şaxta", L"Установка Şaxta", L"Встановлення Şaxta", L"Instalare Şaxta"},
    {L"Şaxta Yenilə", L"Update Şaxta", L"Обновление Şaxta", L"Оновлення Şaxta", L"Actualizare Şaxta"},
    {L"Ekranınızda şaxtalı qış havası", L"Holiday snow on your screen", L"Новогодний снег на вашем экране",
     L"Новорічний сніг на вашому екрані", L"Zăpadă de sărbători pe ecranul tău"},
    {L"Nələr quraşdırılacaq", L"What gets installed", L"Что будет установлено", L"Що буде встановлено",
     L"Ce se instalează"},
    {L"Qar dənələri pəncərələrin üstündə və ya arxasında yağır, kənarlarda yığılır, kursorla qar topları düzəldə, "
     L"Şaxta baba və stickman-lərlə oynaya bilərsiniz.",
     L"Snowflakes fall over or behind your windows, pile up on windows and the taskbar, and the cursor can "
     L"knock the snow off. The snowflake icon lives in the tray.",
     L"Снежинки падают поверх окон или за ними, копятся сугробами на окнах и панели задач, а курсором снег "
     L"можно сбить. Значок снежинки живёт в трее.",
     L"Сніжинки падають поверх вікон або за ними, накопичуються заметами на вікнах і панелі завдань, а курсором "
     L"сніг можна збити. Значок сніжинки живе в треї.",
     L"Fulgii cad peste ferestre sau în spatele lor, se adună în troiene pe ferestre și pe bara de activități, "
     L"iar cursorul poate dărâma zăpada. Pictograma fulgului stă în zona de notificare."},
    {L"Qovluq: ", L"Folder: ", L"Папка: ", L"Папка: ", L"Dosar: "},
    {L"Seçimlər", L"Options", L"Параметры", L"Параметри", L"Opțiuni"},
    {L"Masaüstü qısayolu", L"Desktop shortcut", L"Ярлык на рабочем столе", L"Ярлик на робочому столі",
     L"Comandă rapidă pe desktop"},
    {L"Quraşdırmadan sonra başlat", L"Launch after install", L"Запустить после установки",
     L"Запустити після встановлення", L"Pornește după instalare"},
    {L"Ləğv et", L"Cancel", L"Отмена", L"Скасувати", L"Anulează"},
    {L"Quraşdır", L"Install", L"Установить", L"Встановити", L"Instalează"},
    {L"Yenilə", L"Update", L"Обновить", L"Оновити", L"Actualizează"},
    {L"Fayl bu qovluğa kopyalana bilmədi:\n", L"Could not copy the file to\n", L"Не удалось скопировать файл в папку\n",
     L"Не вдалося скопіювати файл у папку\n", L"Fișierul nu a putut fi copiat în\n"},
    {L"Quraşdırma xətası", L"Installation error", L"Ошибка установки", L"Помилка встановлення", L"Eroare la instalare"},
    {L"Hazırdır! Şaxta tətbiqini Başlat menyusundan aça bilərsiniz.", L"Done! You can start Şaxta from the Start menu.",
     L"Готово! Şaxta можно запустить из меню «Пуск».", L"Готово! Şaxta можна запустити з меню «Пуск».",
     L"Gata! Poți porni Şaxta din meniul Start."},
    // S_UNINSTALL_TITLE .. S_UNINSTALL_LINK
    {L"Şaxta Sil", L"Uninstall Şaxta", L"Удаление Şaxta", L"Видалення Şaxta", L"Dezinstalare Şaxta"},
    {L"Qarı bu kompüterdən təmizlə", L"Remove the snow from this computer", L"Убрать снег с этого компьютера",
     L"Прибрати сніг із цього комп'ютера", L"Elimină zăpada de pe acest computer"},
    {L"Nələr silinəcək", L"What will be removed", L"Что будет удалено", L"Що буде видалено", L"Ce se elimină"},
    {L"Proqram, Başlat menyusu və masaüstü qısayolları, eləcə də avtobaşlatma.",
     L"The program, its Start menu and desktop shortcuts, and autostart.",
     L"Программа, её ярлыки в меню «Пуск» и на рабочем столе, автозапуск.",
     L"Програма, її ярлыки в меню «Пуск» і на робочому столі, автозапуск.",
     L"Programul, comenzile rapide din meniul Start și de pe desktop, pornirea automată."},
    {L"Ayarlarımı da sil", L"Also delete my settings", L"Удалить и мои настройки", L"Видалити й мої налаштування",
     L"Șterge și setările mele"},
    {L"Sil", L"Uninstall", L"Удалить", L"Видалити", L"Dezinstalează"},
    {L"Şaxta silindi", L"Şaxta removed", L"Şaxta удалён", L"Şaxta видалено", L"Şaxta a fost eliminat"},
    {L"Qar əridi. Xoş bayramlar! ❄", L"The snow has melted. Happy holidays! ❄", L"Снег растаял. С наступающим! ❄",
     L"Сніг розтанув. Зі святами! ❄", L"Zăpada s-a topit. Sărbători fericite! ❄"},
    {L"Bağla", L"Close", L"Закрыть", L"Закрити", L"Închide"},
    {L"Şaxta Sil", L"Uninstall Şaxta", L"Удалить Şaxta", L"Видалити Şaxta", L"Dezinstalează Şaxta"},
    // S_CURSOR_WIND
    {L"Külək kursoru izləsin", L"Wind follows cursor", L"Ветер за курсором", L"Вітер за курсором",
     L"Vântul după cursor"},
    // S_SHOW_FALLING
    {L"Yağan qarı göstər", L"Show falling snow", L"Показывать падающий снег", L"Показувати сніг, що падає",
     L"Arată zăpada care cade"},
    // S_AUTHOR, S_STAR_GITHUB
    {L"Müəllif: " APP_AUTHOR, L"by " APP_AUTHOR, L"Автор: " APP_AUTHOR, L"Автор: " APP_AUTHOR,
     L"Autor: " APP_AUTHOR},
    {L"★ GitHub-da ulduzla", L"★ Star it on GitHub", L"★ Поставьте звезду на GitHub", L"★ Поставте зірку на GitHub",
     L"★ Dă-i o stea pe GitHub"},
    {L"Qartəmizləyəni başlat", L"Run snowplow", L"Запустить снегоочиститель", L"Запустити снігоочисник",
     L"Pornește plugul de zăpadă"},
    {L"Pəncərə işıqları", L"Decorative window lights", L"Гирлянды на окнах", L"Гірлянди на вікнах",
     L"Lumini decorative la ferestre"},
    {L"Qar topu rejimi", L"Toggle snowball mode", L"Режим снежков", L"Режим сніжок", L"Modul bulgări de zăpadă"},
    {L"Enerji qənaəti (15 FPS)", L"Energy saver (15 FPS)", L"Енергозбереження (15 FPS)", L"Енергозбереження (15 FPS)",
     L"Economie de energie (15 FPS)"},
    {L"Uçan Şaxta baba", L"Flying Santa & reindeer", L"Санта с оленями", L"Санта з оленями", L"Moș Crăciun cu reni"},
    {L"Stickman qartopu oyunu", L"Stickmen snowball fight", L"Снежки человечков", L"Сніжки чоловічків",
     L"Bătaie cu bulgări (stickmen)"},
};
static_assert(sizeof(kText) / sizeof(kText[0]) == S_COUNT, "translation rows must match enum Str");

int CurrentLang() {
    int l = Cfg().lang;
    if (l >= 0 && l < LANG_COUNT) return l;
    return LANG_AZ;
}

const wchar_t* Tr(Str s) { return kText[s][CurrentLang()]; }

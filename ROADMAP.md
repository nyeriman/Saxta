# Yol xəritəsi

| Mərhələ | İş | Tamamlanma meyarı |
| --- | --- | --- |
| **1 · Araşdırma** ✓ | Üç layihəni müqayisə et və texniki baza seç. | LayerSnow seçimi, mənbə commit-ləri və tətbiqi yoxlamalar [hesabatda](research/stage-1.md) qeyd olunub. |
| **2 · Nüvə** | LayerSnow-u mənbədən yığ. Bir monitorda şəffaf GPU overlay-i yoxla. Pəncərə və taskbar izləməsini, qar hissəciklərini və toqquşmanı qoş. Çoxmonitorlu rejimi və DPI dəyişikliklərini dəstəklə. | Overlay fokus və klikləri tutmur, qar pəncərə və taskbar sərhədlərinə reaksiya verir, fərqli DPI-li monitorlarda düzgün görünür. |
| **3 · Qış rejimi** | Qarın yığılması və kursorla dağılması, qar topu və qar adamı, qarkürüyən maşın, dekorativ işıqlar. | Hər funksiya ayrıca yoxlanır və aktiv qarşılıqlı əlaqə bitəndə adi masaüstü idarəetməsi bərpa olunur. |
| **4 · UI və optimizasiya** | Tray, effekt ayarları, tam ekranda fasilə və enerji qənaəti. | 1080p, 4K və iki monitor ssenarilərində kadr vaxtı və resurs istifadəsi ölçülür. |
| **5 · Alpha** | Quraşdırma paketi, qısa istifadə təlimatı və `v0.1.0` tag-i. | Windows 10 və 11-də quraşdırma, işəsalma və silmə yoxlanır. |

## Növbəti addım

1. ✓ LayerSnow-u mənbədən yığ və overlay pəncərəsinin açıldığını yoxla. [Build və Win32 sınağı](research/stage-2-build.md)
2. ✓ D3D11 `Present` çağırışını hardware adapterdə təsdiqlə. Bir monitorda qarın şəffaf fonda görünüşünü və real kliklərin altdakı tətbiqə çatmasını ayrıca yoxla.
3. Pəncərə izləmə, toqquşma və monitor başına render səthlərini kiçik addımlarla hazırla.

// TimeUtils.js
const TimeUtils = (() => {
    // Funzione principale per inviare una richiesta POST
    const wait = async (ms: number): Promise<void> => {
        return new Promise(resolve => {
            setTimeout(resolve, ms);
        });
    };

    const processAndWait = async <T extends unknown[]>(callback: (...param: T) => unknown, ...param: T): Promise<void> => {
        await callback(...param);
    }

    return {
        wait,
        processAndWait
    };
})();

// Exporta il modulo
export default TimeUtils;
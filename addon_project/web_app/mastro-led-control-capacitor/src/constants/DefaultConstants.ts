const DefaultConstants = (() => {

    const defaultEffects = [
        {
            "name": "MULTICOLOR_CONSTANT_EFFECT",
            "minColorsNumber": 1,
            "maxColorsNumber": 5
        }];

    const defaultEffectOption = "MULTICOLOR_CONSTANT_EFFECT";
    const defaultApHost = "192.168.4.1";
    const debugApp = true;

    return {
        defaultEffects,
        defaultEffectOption,
        defaultApHost,
        debugApp
    };
})();

export default DefaultConstants;